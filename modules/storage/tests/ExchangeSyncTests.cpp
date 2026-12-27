#include "MutexExchangeLock.h"

#include "ms/model/Operations.h"
#include "ms/storage/ExchangeSync.h"
#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/GuardedProjectRepository.h"
#include "ms/storage/ProjectCodec.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ms;
using namespace ms::storage;
namespace fs = std::filesystem;

namespace {

// A temp library pair: A (app), E (exchange), the ledger file, the lock double.
struct Rig {
    fs::path root;
    fs::path a;
    fs::path e;
    fs::path ledger;
    registry::ControlTypeRegistry types;
    MutexExchangeLock lock;
    FileProjectRepository appRepo;
    FileProjectRepository exRepo;

    Rig()
        : root(fs::temp_directory_path() /
               ("ms_exchange_" + std::to_string(std::random_device{}()))),
          a(root / "A"), e(root / "E"), ledger(root / "State" / "exchange-ledger.json"),
          appRepo((fs::create_directories(a), fs::create_directories(e),
                   fs::create_directories(root / "State"), a),
                  types),
          exRepo(e, types) {}
    ~Rig() {
        std::error_code ignore;
        fs::remove_all(root, ignore);
    }
    Rig(const Rig&) = delete;
    Rig& operator=(const Rig&) = delete;

    SyncReport pass(const std::optional<model::ProjectId>& skip = std::nullopt) {
        auto r = syncExchange(a, e, ledger, lock, skip, types);
        REQUIRE(r.ok());
        CHECK_FALSE(lock.held);
        return r.value();
    }
};

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

fs::path file(const fs::path& dir, const std::string& id) { return dir / (id + ".midisurface"); }

model::Project make(const std::string& id, const std::string& name, const std::string& token = "") {
    auto p = model::newProject(name);
    p.id = model::ProjectId{id};
    p.meta.author = token;
    return p;
}

// Rewrites a stored project with a new name (a distinct edit).
void rename(FileProjectRepository& repo, const std::string& id, const std::string& name) {
    auto loaded = repo.load(model::ProjectId{id});
    REQUIRE(loaded.ok());
    auto p = loaded.value().project;
    p.meta.name = name;
    REQUIRE(repo.save(p).ok());
}

std::string nameOf(const fs::path& dir, const std::string& id,
                   const registry::ControlTypeRegistry& t) {
    auto d = ProjectCodec::decode(slurp(file(dir, id)), t);
    REQUIRE(d.ok());
    return d.value().project.meta.name;
}

std::vector<std::string> ids(const fs::path& dir) {
    std::vector<std::string> out;
    for (const auto& f : fs::directory_iterator(dir)) {
        if (f.path().extension() == ".midisurface") {
            out.push_back(f.path().stem().string());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// The id of the one project in `dir` that is not `known`.
std::string otherId(const fs::path& dir, const std::string& known) {
    auto all = ids(dir);
    all.erase(std::remove(all.begin(), all.end(), known), all.end());
    REQUIRE(all.size() == 1);
    return all.front();
}

}  // namespace

TEST_CASE("exchange: FNV-1a 64 test vectors", "[unit][storage]") {
    CHECK(fnv1a64("") == 0xcbf29ce484222325ULL);
    CHECK(fnv1a64("a") == 0xaf63dc4c8601ec8cULL);
    CHECK(fnv1a64("foobar") == 0x85944171f73967e8ULL);
}

TEST_CASE("exchange: ledger round trip; a bad file is an empty ledger", "[unit][storage]") {
    Rig r;
    ExchangeLedger l{{"a", 0xffffffffffffffffULL}, {"b-2", 1}};
    REQUIRE(saveLedger(r.ledger, l).ok());
    CHECK(loadLedger(r.ledger) == l);
    std::ofstream(r.ledger, std::ios::trunc) << "{ nope";
    CHECK(loadLedger(r.ledger).empty());
    CHECK(loadLedger(r.root / "missing.json").empty());
}

TEST_CASE("exchange row 1: equal or both missing only fixes the ledger", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    fs::copy_file(file(r.a, "p1"), file(r.e, "p1"));
    ExchangeLedger stale{{"gone", 5}};  // in L, missing on both sides
    REQUIRE(saveLedger(r.ledger, stale).ok());

    const auto report = r.pass();
    CHECK_FALSE(report.changedApp);
    CHECK_FALSE(report.changedExchange);
    const auto l = loadLedger(r.ledger);
    CHECK(l.size() == 1);
    CHECK(l.at("p1") == fnv1a64(slurp(file(r.a, "p1"))));
}

TEST_CASE("exchange row 2: E changed goes to A, a deletion in E deletes in A", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    REQUIRE(r.appRepo.save(make("p2", "Two")).ok());
    r.pass();  // both reach E
    rename(r.exRepo, "p1", "One edited in AUM");
    REQUIRE(r.exRepo.remove(model::ProjectId{"p2"}).ok());

    const auto report = r.pass();
    CHECK(report.changedApp);
    CHECK(nameOf(r.a, "p1", r.types) == "One edited in AUM");
    CHECK_FALSE(fs::exists(file(r.a, "p2")));
    CHECK(slurp(file(r.a, "p1")) == slurp(file(r.e, "p1")));
}

TEST_CASE("exchange row 3: A changed goes to E, a deletion in A deletes in E", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    REQUIRE(r.appRepo.save(make("p2", "Two")).ok());
    r.pass();
    rename(r.appRepo, "p1", "One edited in app");
    REQUIRE(r.appRepo.remove(model::ProjectId{"p2"}).ok());

    const auto report = r.pass();
    CHECK(report.changedExchange);
    CHECK(nameOf(r.e, "p1", r.types) == "One edited in app");
    CHECK_FALSE(fs::exists(file(r.e, "p2")));
    CHECK(ids(r.a) == ids(r.e));
}

TEST_CASE("exchange row 4: edits on both sides keep both, '(AUM)' on both sides",
          "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    r.pass();
    rename(r.appRepo, "p1", "App edit");
    rename(r.exRepo, "p1", "AUM edit");

    const auto report = r.pass();
    CHECK(report.conflicts == 1);
    CHECK(nameOf(r.a, "p1", r.types) == "App edit");  // A keeps the id
    CHECK(nameOf(r.e, "p1", r.types) == "App edit");
    const auto copy = otherId(r.a, "p1");
    CHECK(otherId(r.e, "p1") == copy);
    CHECK(copy != "p1");
    CHECK(nameOf(r.a, copy, r.types) == "AUM edit (AUM)");
    CHECK(nameOf(r.e, copy, r.types) == "AUM edit (AUM)");
    CHECK(slurp(file(r.a, copy)) == slurp(file(r.e, copy)));
}

TEST_CASE("exchange row 4: delete against edit, the edit wins both ways", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    REQUIRE(r.appRepo.save(make("p2", "Two")).ok());
    r.pass();

    SECTION("A deletes, E edits") {
        REQUIRE(r.appRepo.remove(model::ProjectId{"p1"}).ok());
        rename(r.exRepo, "p1", "E edit");
        r.pass();
        CHECK(nameOf(r.a, "p1", r.types) == "E edit");
        CHECK(nameOf(r.e, "p1", r.types) == "E edit");
    }
    SECTION("E deletes, A edits") {
        REQUIRE(r.exRepo.remove(model::ProjectId{"p2"}).ok());
        rename(r.appRepo, "p2", "A edit");
        r.pass();
        CHECK(nameOf(r.a, "p2", r.types) == "A edit");
        CHECK(nameOf(r.e, "p2", r.types) == "A edit");
    }
    CHECK(ids(r.a) == ids(r.e));
    CHECK(ids(r.a).size() == 2);
}

TEST_CASE("exchange: both sides delete the same project", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    r.pass();
    REQUIRE(r.appRepo.remove(model::ProjectId{"p1"}).ok());
    REQUIRE(r.exRepo.remove(model::ProjectId{"p1"}).ok());
    r.pass();
    CHECK(loadLedger(r.ledger).empty());
}

TEST_CASE("exchange: the open project is skipped, merged after closing", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    r.pass();
    rename(r.exRepo, "p1", "E edit");
    const auto before = slurp(file(r.a, "p1"));

    const auto report = r.pass(model::ProjectId{"p1"});
    CHECK_FALSE(report.changedApp);
    CHECK(slurp(file(r.a, "p1")) == before);

    r.pass();  // closed: E's edit goes to A
    CHECK(nameOf(r.a, "p1", r.types) == "E edit");

    // edits on both sides while open become a conflict, both kept
    rename(r.exRepo, "p1", "E again");
    rename(r.appRepo, "p1", "A again");
    r.pass(model::ProjectId{"p1"});
    CHECK(ids(r.a).size() == 1);
    CHECK(r.pass().conflicts == 1);
    CHECK(ids(r.a).size() == 2);
}

TEST_CASE("exchange: a second pass changes nothing", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    REQUIRE(r.exRepo.save(make("p2", "Two")).ok());
    r.pass();
    rename(r.appRepo, "p1", "A edit");
    rename(r.exRepo, "p1", "E edit");
    r.pass();

    const auto ledger = slurp(r.ledger);
    std::map<std::string, std::string> snapshot;
    for (const auto* dir : {&r.a, &r.e}) {
        for (const auto& id : ids(*dir)) {
            snapshot[dir->string() + id] = slurp(file(*dir, id));
        }
    }
    const auto again = r.pass();
    CHECK_FALSE(again.changedApp);
    CHECK_FALSE(again.changedExchange);
    CHECK(again.conflicts == 0);
    CHECK(slurp(r.ledger) == ledger);
    for (const auto& [key, bytes] : snapshot) {
        const auto dir = key.starts_with(r.a.string()) ? r.a : r.e;
        CHECK(slurp(file(dir, key.substr(dir.string().size()))) == bytes);
    }
}

TEST_CASE("exchange: a crash between the file writes and the ledger write heals",
          "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    REQUIRE(r.appRepo.save(make("p2", "Two")).ok());
    r.pass();
    const auto oldLedger = slurp(r.ledger);

    // a pass that copied both edits and died before writing L
    rename(r.appRepo, "p1", "A edit");
    rename(r.exRepo, "p2", "E edit");
    fs::copy_file(file(r.a, "p1"), file(r.e, "p1"), fs::copy_options::overwrite_existing);
    fs::copy_file(file(r.e, "p2"), file(r.a, "p2"), fs::copy_options::overwrite_existing);
    {
        std::ofstream(r.ledger, std::ios::trunc) << oldLedger;
    }

    const auto report = r.pass();
    CHECK_FALSE(report.changedApp);
    CHECK_FALSE(report.changedExchange);
    CHECK(report.conflicts == 0);
    CHECK(ids(r.a).size() == 2);
    const auto l = loadLedger(r.ledger);
    CHECK(l.at("p1") == fnv1a64(slurp(file(r.a, "p1"))));
    CHECK(l.at("p2") == fnv1a64(slurp(file(r.a, "p2"))));
}

TEST_CASE("exchange: a lost ledger deletes nothing", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("onlyA", "A")).ok());
    REQUIRE(r.exRepo.save(make("onlyE", "E")).ok());
    REQUIRE(r.appRepo.save(make("same", "S")).ok());
    fs::copy_file(file(r.a, "same"), file(r.e, "same"));
    REQUIRE(r.appRepo.save(make("diff", "D-app")).ok());
    REQUIRE(r.exRepo.save(make("diff", "D-aum")).ok());
    // no ledger at all

    const auto report = r.pass();
    CHECK(report.conflicts == 1);
    CHECK(ids(r.a) == ids(r.e));
    CHECK(ids(r.a).size() == 5);  // onlyA onlyE same diff + the copy
    CHECK(nameOf(r.a, "diff", r.types) == "D-app");
}

TEST_CASE("exchange: a pass holds the lock only inside the call", "[unit][storage]") {
    Rig r;
    r.pass();
    CHECK(r.lock.taken == 1);
    CHECK_FALSE(r.lock.held);
}

TEST_CASE("guarded: save matching the base writes, one with a stale base makes a copy",
          "[unit][storage]") {
    Rig r;
    GuardedProjectRepository g(r.e, r.types, r.lock);
    REQUIRE(g.save(make("p1", "One")).ok());  // new: file missing
    auto loaded = g.load(model::ProjectId{"p1"});
    REQUIRE(loaded.ok());
    auto p = loaded.value().project;
    p.meta.name = "Two";
    REQUIRE(g.save(p).ok());
    CHECK(nameOf(r.e, "p1", r.types) == "Two");

    rename(r.exRepo, "p1", "Elsewhere");  // somebody else
    p.meta.name = "Mine";
    REQUIRE(g.save(p).ok());
    CHECK(nameOf(r.e, "p1", r.types) == "Elsewhere");  // untouched
    const auto copy = otherId(r.e, "p1");
    CHECK(nameOf(r.e, copy, r.types) == "Mine (AUM)");

    p.meta.name = "Mine again";  // the same conflict goes on in the same copy
    REQUIRE(g.save(p).ok());
    CHECK(ids(r.e).size() == 2);
    CHECK(nameOf(r.e, copy, r.types) == "Mine again (AUM)");
    CHECK_FALSE(r.lock.held);
}

TEST_CASE("guarded: placementOf follows the conflict copy and reports its base",
          "[unit][storage]") {
    Rig r;
    GuardedProjectRepository g(r.e, r.types, r.lock);
    const model::ProjectId p1{"p1"};
    CHECK_FALSE(g.placementOf(p1).base.has_value());
    REQUIRE(g.save(make("p1", "One")).ok());
    auto placed = g.placementOf(p1);
    CHECK(placed.id == p1);
    CHECK_FALSE(placed.isCopy);
    CHECK(placed.base == fnv1a64(slurp(file(r.e, "p1"))));

    rename(r.exRepo, "p1", "Elsewhere");
    REQUIRE(g.save(make("p1", "Mine")).ok());
    const auto copy = otherId(r.e, "p1");
    placed = g.placementOf(p1);
    CHECK(placed.isCopy);
    CHECK(placed.id.value() == copy);
    CHECK(placed.copyName == "Mine (AUM)");
    CHECK(placed.base == fnv1a64(slurp(file(r.e, copy))));
}

TEST_CASE("guarded: a missing file is re-created under the old id", "[unit][storage]") {
    Rig r;
    GuardedProjectRepository g(r.e, r.types, r.lock);
    REQUIRE(g.save(make("p1", "One")).ok());
    REQUIRE(g.load(model::ProjectId{"p1"}).ok());
    REQUIRE(r.exRepo.remove(model::ProjectId{"p1"}).ok());  // deleted elsewhere
    REQUIRE(g.save(make("p1", "Edited")).ok());
    CHECK(ids(r.e) == std::vector<std::string>{"p1"});
    CHECK(nameOf(r.e, "p1", r.types) == "Edited");
}

TEST_CASE("guarded: two guards on one project make one copy", "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("p1", "One")).ok());
    GuardedProjectRepository g1(r.e, r.types, r.lock);
    GuardedProjectRepository g2(r.e, r.types, r.lock);
    auto p1 = g1.load(model::ProjectId{"p1"}).value().project;
    auto p2 = g2.load(model::ProjectId{"p1"}).value().project;
    p1.meta.name = "From one";
    p2.meta.name = "From two";
    REQUIRE(g1.save(p1).ok());
    REQUIRE(g2.save(p2).ok());
    CHECK(nameOf(r.e, "p1", r.types) == "From one");
    CHECK(ids(r.e).size() == 2);
    CHECK(nameOf(r.e, otherId(r.e, "p1"), r.types) == "From two (AUM)");
}

TEST_CASE("guarded: a remove with a stale base keeps the file and reports it", "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("p1", "One")).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    REQUIRE(g.load(model::ProjectId{"p1"}).ok());
    rename(r.exRepo, "p1", "Elsewhere");

    const auto removed = g.remove(model::ProjectId{"p1"});
    REQUIRE_FALSE(removed.ok());
    CHECK(removed.error().code == "storage.exchange.remove_stale");
    CHECK(fs::exists(file(r.e, "p1")));

    REQUIRE(g.load(model::ProjectId{"p1"}).ok());  // up to date now
    CHECK(g.remove(model::ProjectId{"p1"}).ok());
    CHECK_FALSE(fs::exists(file(r.e, "p1")));
}

TEST_CASE("guarded: noteBase declares the state of a restored session", "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("p1", "One")).ok());
    const auto bytes = slurp(file(r.e, "p1"));
    GuardedProjectRepository g(r.e, r.types, r.lock);
    auto p = make("p1", "Edited in session");

    g.noteBase(model::ProjectId{"p1"}, fnv1a64(bytes));
    REQUIRE(g.save(p).ok());
    CHECK(ids(r.e).size() == 1);  // base matched: written in place

    GuardedProjectRepository stale(r.e, r.types, r.lock);
    stale.noteBase(model::ProjectId{"p1"}, fnv1a64(bytes));  // the old state
    REQUIRE(stale.save(make("p1", "Late")).ok());
    CHECK(ids(r.e).size() == 2);
}

// --- no-loss property ---------------------------------------------------------------------------
//
// Random edits and deletes on A, on two guarded writers on E, and sync passes. Every saved version
// carries a unique token in meta.author. An editor operation may legitimately remove only the
// token of the file it overwrote or deleted on a matching base ("obsolete"); every other token
// must stay in A or E after every step, and a pass must never remove a live one. At the end A and
// E converge.

namespace {

using Tokens = std::map<std::string, std::string>;  // id -> token

// The token is read from the text (a decode per file per step would make the test crawl).
Tokens tokensOf(const fs::path& dir, const registry::ControlTypeRegistry& /*types*/) {
    Tokens out;
    for (const auto& id : ids(dir)) {
        const auto text = slurp(file(dir, id));
        const auto key = text.find("\"author\"");
        REQUIRE(key != std::string::npos);
        const auto open = text.find('"', text.find(':', key));
        out[id] = text.substr(open + 1, text.find('"', open + 1) - open - 1);
    }
    return out;
}

std::set<std::string> unionOf(const Tokens& x, const Tokens& y) {
    std::set<std::string> out;
    for (const auto* m : {&x, &y}) {
        for (const auto& kv : *m) {
            out.insert(kv.second);
        }
    }
    return out;
}

struct Writer {
    GuardedProjectRepository repo;
    std::map<std::string, model::Project> held;  // what this instance last loaded or saved
    std::map<std::string, std::string>
        heldToken;  // logical id -> token of `held` (the parent of a save)
    std::map<std::string, std::string> listedToken;  // file id -> token the last list() showed
    std::map<std::string, std::string> baseToken;  // file id -> token it holds as that file's base
};

}  // namespace

TEST_CASE("exchange: no-loss property over random edits, deletes, saves and passes",
          "[unit][storage]") {
    for (const std::uint32_t seed : {1U, 2U, 3U, 4U, 0xC0FFEEU, 20261222U}) {
        INFO("seed " << seed);
        Rig r;
        std::mt19937 rng(seed);
        const auto pick = [&](std::size_t n) -> std::size_t { return rng() % n; };
        Writer w[2] = {{GuardedProjectRepository(r.e, r.types, r.lock), {}, {}, {}, {}},
                       {GuardedProjectRepository(r.e, r.types, r.lock), {}, {}, {}, {}}};
        std::set<std::string> live;  // tokens saved and not obsoleted
        int counter = 0;
        const auto next = [&] { return "t" + std::to_string(++counter); };
        const auto ensureLive = [&] {
            const auto have = unionOf(tokensOf(r.a, r.types), tokensOf(r.e, r.types));
            for (const auto& t : live) {
                INFO("lost token " << t << " at counter " << counter);
                REQUIRE(have.contains(t));
            }
        };
        // Ids made by the code under test are random, so choices are made by token order, which
        // depends on the seed only: a failing seed replays.
        int idCounter = 0;
        const auto freshId = [&] { return "n" + std::to_string(++idCounter); };
        const auto idFrom = [&](const Tokens& t) {
            std::vector<std::pair<int, std::string>> byToken;
            for (const auto& [id, token] : t) {
                byToken.emplace_back(std::stoi(token.substr(1)), id);
            }
            std::sort(byToken.begin(), byToken.end());
            return byToken[pick(byToken.size())].second;
        };
        const auto heldId = [&](const Writer& me, std::size_t n) {
            std::vector<std::pair<int, std::string>> byToken;
            for (const auto& entry : me.held) {
                byToken.emplace_back(std::stoi(me.heldToken.at(entry.first).substr(1)),
                                     entry.first);
            }
            std::sort(byToken.begin(), byToken.end());
            return byToken[n % byToken.size()].second;
        };

        for (int step = 0; step < 300; ++step) {
            INFO("step " << step);
            const auto op = pick(100);
            const auto ta = tokensOf(r.a, r.types);
            const auto te = tokensOf(r.e, r.types);
            if (op < 22) {  // the app edits (or creates) a project in A
                const bool fresh = ta.empty() || pick(4) == 0;
                const auto id = fresh ? freshId() : idFrom(ta);
                auto p = make(id, "n" + std::to_string(counter), next());
                if (!fresh) {
                    live.erase(ta.at(id));  // overwritten on its own base
                }
                REQUIRE(r.appRepo.save(p).ok());
                live.insert(p.meta.author);
            } else if (op < 28 && !ta.empty()) {  // the app deletes
                const auto id = idFrom(ta);
                live.erase(ta.at(id));
                REQUIRE(r.appRepo.remove(model::ProjectId{id}).ok());
            } else if (op < 70) {  // a guarded writer on E
                auto& me = w[pick(2)];
                const auto what = pick(10);
                std::string newToken;
                std::optional<std::string> removedId;  // a remove acts on this file only
                std::optional<std::string> parent;     // the version a save descends from
                if (what < 2 && !te.empty()) {         // load
                    const auto id = idFrom(te);
                    auto l = me.repo.load(model::ProjectId{id});
                    REQUIRE(l.ok());
                    me.held[id] = l.value().project;
                    me.heldToken[id] = te.at(id);
                    me.baseToken[id] = te.at(id);
                } else if (what == 2) {  // list: what it shows is what a remove may act on
                    REQUIRE(me.repo.list().ok());
                    me.listedToken = te;
                } else if (what < 8) {  // save a held project, or a new one
                    const bool fresh = me.held.empty() || pick(5) == 0;
                    std::string id;
                    model::Project p;
                    if (fresh) {
                        id = freshId();
                        p = make(id, "w" + std::to_string(counter));
                    } else {
                        id = heldId(me, pick(me.held.size()));
                        p = me.held.at(id);
                    }
                    if (me.heldToken.contains(id)) {
                        parent = me.heldToken.at(id);
                    }
                    newToken = next();
                    p.meta.author = newToken;
                    p.meta.name = "w" + std::to_string(counter);
                    REQUIRE(me.repo.save(p).ok());
                    live.insert(newToken);
                    me.heldToken[id] = newToken;
                    me.held[id] = p;       // after a copy, later saves of `id` go to the copy
                } else if (!te.empty()) {  // remove a held or any listed project
                    const auto id = (!me.held.empty() && pick(2) == 0) ? heldId(me, 0) : idFrom(te);
                    (void)me.repo.remove(model::ProjectId{id});  // refused when its base is stale
                    removedId = id;
                    me.held.erase(id);
                }
                // The oracle: a write may replace or delete only the version this writer holds as
                // that file's base.
                const auto after = tokensOf(r.e, r.types);
                for (const auto& [f, t] : te) {
                    if (!after.contains(f) || after.at(f) != t) {
                        INFO("file " << f << " lost token " << t << " without being its base");
                        if (removedId) {
                            INFO("remove of " << *removedId << " touched file " << f);
                            REQUIRE(f == *removedId);
                        }
                        const bool isBase = me.baseToken.contains(f) && me.baseToken.at(f) == t;
                        const bool wasShown = removedId && me.listedToken.contains(f) &&
                                              me.listedToken.at(f) == t;  // only a remove
                        REQUIRE((isBase || wasShown));
                        if (!newToken.empty() && after.contains(f)) {  // overwritten by a save
                            INFO("save overwrote " << t << " parent " << parent.value_or("none")
                                                   << " newToken " << newToken << " held "
                                                   << me.held.size());
                            REQUIRE(parent == t);
                        }
                        live.erase(t);
                        me.baseToken.erase(f);
                    }
                }
                for (const auto& [f, t] : after) {
                    if (!newToken.empty() && t == newToken) {
                        me.baseToken[f] = t;
                    }
                }
            } else if (op < 98) {  // a sync pass, sometimes with a project open in the app
                std::optional<model::ProjectId> skip;
                if (!ta.empty() && pick(5) == 0) {
                    skip = model::ProjectId{idFrom(ta)};
                }
                const auto ledgerBefore = slurp(r.ledger);
                r.pass(skip);
                if (pick(10) == 0) {  // a crash after the file writes, before the ledger write
                    std::ofstream(r.ledger, std::ios::binary | std::ios::trunc) << ledgerBefore;
                    if (ledgerBefore.empty()) {
                        fs::remove(r.ledger);
                    }
                }
            } else {  // the ledger is lost
                std::error_code ignore;
                fs::remove(r.ledger, ignore);
            }
            ensureLive();
        }

        r.pass();
        r.pass();
        ensureLive();
        CHECK(ids(r.a) == ids(r.e));
        for (const auto& id : ids(r.a)) {
            CHECK(slurp(file(r.a, id)) == slurp(file(r.e, id)));
        }
        CHECK_FALSE(r.pass().changedApp);
    }
}

// --- fix round 1 --------------------------------------------------------------------------------

namespace {

// A file nobody can read. Where permissions cannot make it so (Windows, where std::filesystem
// only sets the read-only attribute, or a run as root) the test is skipped.
struct Unreadable {
    fs::path path;
    explicit Unreadable(fs::path p) : path(std::move(p)) {
        fs::permissions(path, fs::perms::none);
        if (std::ifstream(path).is_open()) {
            restore();
            SKIP("this platform cannot make a file unreadable");
        }
    }
    ~Unreadable() { restore(); }
    void restore() const {
        fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write |
                                  fs::perms::group_read | fs::perms::others_read);
    }
    Unreadable(const Unreadable&) = delete;
    Unreadable& operator=(const Unreadable&) = delete;
};

std::size_t countProjects(const fs::path& dir) { return ids(dir).size(); }

}  // namespace

TEST_CASE("guarded: a fresh load ends the redirect, the conflict copy is not overwritten",
          "[unit][storage]") {
    Rig r;
    auto p = make("song", "Song", "v0");
    REQUIRE(r.exRepo.save(p).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    auto mine = g.load(p.id).value().project;
    rename(r.exRepo, "song", "App edit");  // the app's edit reaches E
    mine.meta.author = "plugin-edit-1";
    REQUIRE(g.save(mine).ok());  // stale: copy "(AUM)"
    const auto copy = otherId(r.e, "song");

    auto fresh = g.load(p.id).value().project;  // reopened: the app's version
    fresh.meta.author = "plugin-edit-2";
    REQUIRE(g.save(fresh).ok());
    CHECK(nameOf(r.e, copy, r.types).ends_with("(AUM)"));
    const auto tokens = tokensOf(r.e, r.types);
    CHECK(tokens.at(copy) == "plugin-edit-1");    // the copy is intact
    CHECK(tokens.at("song") == "plugin-edit-2");  // the new edit went to the project itself
    CHECK(ids(r.e).size() == 2);

    // noteBase ends it as well
    GuardedProjectRepository h(r.e, r.types, r.lock);
    auto q = h.load(model::ProjectId{"song"}).value().project;
    rename(r.exRepo, "song", "Again elsewhere");
    q.meta.author = "plugin-edit-3";
    REQUIRE(h.save(q).ok());
    REQUIRE(ids(r.e).size() == 3);
    h.noteBase(model::ProjectId{"song"}, hashFile(file(r.e, "song")).value());
    q.meta.author = "plugin-edit-4";
    REQUIRE(h.save(q).ok());
    CHECK(ids(r.e).size() == 3);
    CHECK(tokensOf(r.e, r.types).at("song") == "plugin-edit-4");
}

TEST_CASE("guarded: deleting the original after a conflict keeps the copy", "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("song", "Song", "v0")).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    auto mine = g.load(model::ProjectId{"song"}).value().project;
    rename(r.exRepo, "song", "App edit");
    mine.meta.author = "plugin-edit-1";
    REQUIRE(g.save(mine).ok());
    const auto copy = otherId(r.e, "song");

    // the user sees both cards (a list refreshes the stale base of the original) and deletes "Song"
    REQUIRE(g.list().ok());
    REQUIRE(g.remove(model::ProjectId{"song"}).ok());
    CHECK(ids(r.e) == std::vector<std::string>{copy});
    CHECK(tokensOf(r.e, r.types).at(copy) == "plugin-edit-1");
    CHECK(g.remove(model::ProjectId{"song"}).ok());  // a second delete is not refused
    CHECK(ids(r.e).size() == 1);
}

TEST_CASE("guarded: the facade closes the open project into the copy, then deletes the original",
          "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("song", "Song", "v0")).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    auto open = g.load(model::ProjectId{"song"}).value().project;
    rename(r.exRepo, "song", "App edit");
    open.meta.author = "plugin-edit-1";
    REQUIRE(g.save(open).ok());  // autosave: stale, copy
    open.meta.author = "plugin-edit-2";
    REQUIRE(g.save(open).ok());  // closeProject saves again: into the same copy
    REQUIRE(g.list().ok());
    REQUIRE(g.remove(model::ProjectId{"song"}).ok());  // deleteProject
    const auto copy = otherId(r.e, "song-gone");
    CHECK(tokensOf(r.e, r.types).at(copy) == "plugin-edit-2");
    CHECK(ids(r.e).size() == 1);
}

TEST_CASE("guarded: a listed but never loaded project can be removed", "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("p1", "One")).ok());
    REQUIRE(r.exRepo.save(make("p2", "Two")).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    REQUIRE(g.list().ok());
    rename(r.exRepo, "p2", "Changed after listing");
    CHECK(g.remove(model::ProjectId{"p1"}).ok());
    CHECK_FALSE(fs::exists(file(r.e, "p1")));
    const auto stale = g.remove(model::ProjectId{"p2"});  // changed since it was shown
    REQUIRE_FALSE(stale.ok());
    CHECK(stale.error().code == "storage.exchange.remove_stale");
}

TEST_CASE("guarded: an unreadable file is not missing, nothing is written or removed",
          "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("p1", "One", "v0")).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    auto p = g.load(model::ProjectId{"p1"}).value().project;
    const auto before = slurp(file(r.e, "p1"));
    {
        const Unreadable locked(file(r.e, "p1"));
        p.meta.author = "edit";
        const auto saved = g.save(p);
        REQUIRE_FALSE(saved.ok());
        CHECK(saved.error().code == "storage.exchange.unreadable");
        CHECK_FALSE(g.remove(model::ProjectId{"p1"}).ok());
    }
    CHECK(slurp(file(r.e, "p1")) == before);
    CHECK(ids(r.e).size() == 1);
}

TEST_CASE("exchange: an emptied exchange folder does not delete the app library",
          "[unit][storage]") {
    Rig r;
    for (const auto* id : {"p1", "p2", "p3"}) {
        REQUIRE(r.appRepo.save(make(id, id)).ok());
    }
    r.pass();
    fs::remove_all(r.e);  // the group container was reset
    fs::create_directories(r.e);
    r.pass();
    CHECK(countProjects(r.a) == 3);
    CHECK(countProjects(r.e) == 3);  // copied back
    fs::remove_all(r.e);             // and gone altogether
    r.pass();
    CHECK(countProjects(r.a) == 3);
    CHECK(countProjects(r.e) == 3);
}

TEST_CASE("exchange: an emptied app folder does not delete the exchange library",
          "[unit][storage]") {
    Rig r;
    for (const auto* id : {"p1", "p2", "p3"}) {
        REQUIRE(r.exRepo.save(make(id, id)).ok());
    }
    r.pass();
    fs::remove_all(r.a);
    fs::create_directories(r.a);
    r.pass();
    CHECK(countProjects(r.e) == 3);
    CHECK(countProjects(r.a) == 3);
}

TEST_CASE("exchange: deleting the last project is still a deletion", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    r.pass();
    REQUIRE(r.appRepo.remove(model::ProjectId{"p1"}).ok());
    r.pass();
    CHECK(countProjects(r.e) == 0);
}

TEST_CASE("exchange: an unreadable file is skipped, never treated as deleted", "[unit][storage]") {
    Rig r;
    REQUIRE(r.appRepo.save(make("p1", "One")).ok());
    REQUIRE(r.appRepo.save(make("p2", "Two")).ok());
    r.pass();
    rename(r.appRepo, "p1", "A edit");
    const auto ledger = slurp(r.ledger);
    {
        const Unreadable locked(file(r.e, "p1"));
        rename(r.appRepo, "p2", "A edit two");
        const auto report = r.pass();
        CHECK(report.skipped == std::vector<std::string>{"p1"});
        CHECK(fs::exists(file(r.e, "p1")));
        CHECK(fs::exists(file(r.a, "p1")));
        CHECK(nameOf(r.e, "p2", r.types) == "A edit two");  // the others go on
    }
    r.pass();  // readable again
    CHECK(nameOf(r.e, "p1", r.types) == "A edit");
    CHECK(slurp(r.ledger) != ledger);
}

TEST_CASE("exchange: skipped ids of a lost-replica pass are not deleted by the next pass",
          "[unit][storage]") {
    Rig r;
    for (const auto* id : {"p1", "p2", "p3", "p4"}) {
        REQUIRE(r.appRepo.save(make(id, id)).ok());
    }
    r.pass();
    fs::remove_all(r.e);  // the replica is lost
    fs::create_directories(r.e);
    {
        // p2 is open in the app, p3 cannot be read in A this time
        const Unreadable locked(file(r.a, "p3"));
        const auto report = r.pass(model::ProjectId{"p2"});
        CHECK(report.skipped == std::vector<std::string>{"p3"});
    }
    r.pass();  // a normal pass
    CHECK(ids(r.a) == std::vector<std::string>{"p1", "p2", "p3", "p4"});
    CHECK(ids(r.e) == ids(r.a));
}

TEST_CASE("guarded: a listing lets a remove act but never lets a save overwrite",
          "[unit][storage]") {
    Rig r;
    REQUIRE(r.exRepo.save(make("p1", "One", "v0")).ok());
    GuardedProjectRepository g(r.e, r.types, r.lock);
    REQUIRE(g.list().ok());
    auto p = make("p1", "From memory", "mine");  // content that does not descend from the file
    REQUIRE(g.save(p).ok());
    CHECK(tokensOf(r.e, r.types).at("p1") == "v0");  // not overwritten: a copy was made
    CHECK(ids(r.e).size() == 2);
}
