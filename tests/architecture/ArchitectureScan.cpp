#include "ArchitectureScan.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace ms::archtest {

namespace fs = std::filesystem;

std::string Violation::text() const {
    return file + ":" + std::to_string(line) + ": " + rule + ": " + message;
}

namespace {

struct Module {
    std::string name;
    std::string layer;
    std::vector<std::string> deps;
    std::vector<std::string> roots;
    int manifestLine = 0;
    std::string dir;  // relative to the root, parent of the first source root
    bool pure() const {
        return layer == "domain" || layer == "application_logic" || layer == "presentation";
    }
};

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    for (std::string item; std::getline(ss, item, sep);) {
        if (!item.empty()) {
            out.push_back(item);
        }
    }
    return out;
}

std::vector<std::string> readLines(const fs::path& file) {
    std::ifstream in(file);
    std::vector<std::string> lines;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') {  // CRLF checkouts
            l.pop_back();
        }
        lines.push_back(l);
    }
    return lines;
}

std::string rel(const fs::path& root, const fs::path& p) {
    return p.lexically_relative(root).generic_string();
}

bool startsWith(const std::string& s, const std::string& prefix) { return s.starts_with(prefix); }

// Inner layers first; an edge may point to the same or a smaller rank (AR-8).
int layerRank(const std::string& layer) {
    static const std::vector<std::string> order{"domain", "application_logic", "presentation",
                                                "adapter", "composition"};
    return static_cast<int>(std::find(order.begin(), order.end(), layer) - order.begin());
}

// NOLINTBEGIN(cert-err58-cpp,bugprone-throwing-static-initialization): this test tool builds its
// tables at start-up; a throw there aborts the run visibly.
const std::vector<std::string> kGuiJuce{"juce_graphics", "juce_gui_basics", "juce_gui_extra",
                                        "juce_audio_utils", "juce_opengl"};
// lower case: matched case-insensitively; a trailing '/' means a directory component
const std::vector<std::string> kOsHeaders{"coremidi/", "foundation/",   "uikit/",
                                          "appkit/",   "coreaudiokit/", "windows.h",
                                          "unistd.h",  "pthread.h",     "dispatch/"};
// ponytail: line scanner; block comments, #include through a macro, line continuations and
// macro-hidden platform names are not recognised; add a comment stripper if a false positive
// appears
const std::regex kInclude(R"(^\s*#\s*include\s*([<"])([^>"]+)[>"])");
const std::regex kCondition(
    R"(^\s*#\s*(if|ifdef|ifndef|elif)\b.*\b(__APPLE__|_WIN32|_MSC_VER|__ANDROID__|__linux__|TARGET_OS_\w+|JUCE_\w+))");
// NOLINTEND(cert-err58-cpp,bugprone-throwing-static-initialization)

// Files that cannot hold an include: everything else under a module folder is scanned,
// whatever its extension (an .ipp or extensionless file can be included).
bool skipFile(const fs::path& p) {
    static const std::set<std::string> ext{".cmake", ".md", ".txt", ".json"};
    return ext.contains(p.extension().string());
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::vector<std::string> components(const std::string& path) { return split(path, '/'); }

struct ClassHead {
    std::string name;
    std::vector<std::string> bases;  // unqualified, without template arguments
    std::string file;
    std::string module;  // name of the module that holds the class
    int line = 0;
    bool isDouble = false;
    bool hasBase(const std::string& port) const {
        return std::find(bases.begin(), bases.end(), port) != bases.end();
    }
};

// Index one past the end of the raw string literal whose opening quote is at in[quote].
std::size_t rawStringEnd(const std::string& in, std::size_t quote) {
    const auto open = in.find('(', quote);
    if (open == std::string::npos) {
        return in.size();
    }
    const std::string terminator = ")" + in.substr(quote + 1, open - quote - 1) + "\"";
    const auto close = in.find(terminator, open);
    return close == std::string::npos ? in.size() : close + terminator.size();
}

// Index one past the end of the string or character literal opened at in[quote].
std::size_t quotedEnd(const std::string& in, std::size_t quote) {
    std::size_t i = quote + 1;
    while (i < in.size() && in[i] != in[quote] && in[i] != '\n') {
        i += in[i] == '\\' ? std::size_t{2} : std::size_t{1};
    }
    return std::min(i + 1, in.size());
}

// The text with // and /* */ comments blanked, string, character and raw string literals kept,
// newlines kept (so offsets map to the same lines).
std::string stripComments(const std::vector<std::string>& lines) {
    std::string in;
    for (const auto& l : lines) {
        in += l;
        in += '\n';
    }
    std::string out;
    out.reserve(in.size());
    std::size_t i = 0;
    while (i < in.size()) {
        const char c = in[i];
        const char next = i + 1 < in.size() ? in[i + 1] : '\0';
        std::size_t end = i + 1;
        if (c == '/' && next == '/') {
            end = std::min(in.find('\n', i), in.size());
        } else if (c == '/' && next == '*') {
            const auto close = in.find("*/", i + 2);
            end = close == std::string::npos ? in.size() : close + 2;
            out.append(static_cast<std::size_t>(
                           std::count(in.begin() + static_cast<std::ptrdiff_t>(i),
                                      in.begin() + static_cast<std::ptrdiff_t>(end), '\n')),
                       '\n');
        } else if (c == '"' && i > 0 && in[i - 1] == 'R') {
            end = rawStringEnd(in, i);
            out.append(in, i, end - i);
        } else if (c == '"' || c == '\'') {
            end = quotedEnd(in, i);
            out.append(in, i, end - i);
        } else {
            out += c;
        }
        i = end;
    }
    return out;
}

// "public ns::A<T>, virtual B" -> {"A", "B"}
std::vector<std::string> parseBases(const std::string& list) {
    std::vector<std::string> bases;
    std::string cur;
    int depth = 0;
    const auto flush = [&] {
        std::stringstream ss(cur);
        std::string word;
        std::string last;
        while (ss >> word) {
            if (word != "public" && word != "protected" && word != "private" && word != "virtual") {
                last += word;
            }
        }
        for (const char* ns : {"std::", "juce::", "Catch::", "nlohmann::", "::std::", "::juce::",
                               "::Catch::", "::nlohmann::"}) {
            if (last.starts_with(ns)) {  // third-party code is never one of our ports
                cur.clear();
                return;
            }
        }
        const auto colon = last.rfind(':');
        if (colon != std::string::npos) {
            last = last.substr(colon + 1);
        }
        if (!last.empty()) {
            bases.push_back(last);
        }
        cur.clear();
    };
    for (const char c : list) {
        if (c == '<') {
            ++depth;
        } else if (c == '>') {
            --depth;
        } else if (c == ',' && depth == 0) {
            flush();
        } else if (depth == 0) {
            cur += c;
        }
    }
    flush();
    return bases;
}

// ponytail: text scan of class heads ("class|struct [Outer::]Name [final] : bases {"). What it
// does not recognise passes, and what it cannot tell apart is reported: a base named through a
// type alias; a word between the class key and the name (alignas(..), an export macro); an
// explicit specialisation; a '>' inside the template argument of an earlier base; derivation
// through another implementation (only direct bases count); a run inside #if 0. A head inside a
// string literal or a macro body is reported. Use a real parser if any of this ever matters.
void findClassHeads(const std::string& code, const std::string& file, const std::string& module,
                    bool isDouble, std::vector<ClassHead>& out) {
    static const std::regex head(
        R"((\benum\s+)?\b(class|struct)\s+(\[\[[^\]]*\]\]\s*)?((?:\w+\s*::\s*)*\w+)\s*(final\s*)?:(?!:))");
    for (auto it = std::sregex_iterator(code.begin(), code.end(), head);
         it != std::sregex_iterator(); ++it) {
        if ((*it)[1].matched) {  // enum class X : underlying
            continue;
        }
        const auto from = static_cast<std::size_t>(it->position() + it->length());
        const auto end = code.find_first_of("{;", from);
        if (end == std::string::npos || code[end] != '{') {
            continue;
        }
        ClassHead h;
        h.name = (*it)[4].str();
        h.name = h.name.substr(h.name.rfind(':') == std::string::npos ? 0 : h.name.rfind(':') + 1);
        h.bases = parseBases(code.substr(from, end - from));
        h.file = file;
        h.module = module;
        h.line =
            1 + static_cast<int>(std::count(code.begin(), code.begin() + it->position(), '\n'));
        h.isDouble = isDouble;
        out.push_back(std::move(h));
    }
}

class Scanner {
public:
    Scanner(const Config& c, Stats* stats) : cfg_(c), stats_(stats) {}

    std::vector<Violation> run() {
        readManifest();
        for (const auto& m : modules_) {
            scanSources(m);
            checkTests(m);
        }
        checkGraph();
        checkPorts();
        if (stats_) {
            stats_->modules = static_cast<int>(modules_.size());
            stats_->files = files_;
        }
        return out_;
    }

private:
    void add(const std::string& rule, const std::string& file, int line, const std::string& msg) {
        Violation v{rule, file, line, msg};
        if (std::none_of(out_.begin(), out_.end(),
                         [&](const Violation& o) { return o.text() == v.text(); })) {
            out_.push_back(v);
        }
    }

    // A manifest line that cannot be trusted is a violation: skipping it would switch rules off.
    void readManifest() {
        const std::string mf = rel(cfg_.root, cfg_.manifest);
        int n = 0;
        for (const auto& l : readLines(cfg_.manifest)) {
            ++n;
            if (l.empty()) {
                continue;
            }
            const auto col = split(l, ' ');
            if (col.size() != 4) {
                add("manifest", mf, n,
                    "expected 4 columns <module> <layer> <deps> <roots>, found " +
                        std::to_string(col.size()));
                continue;
            }
            Module m;
            m.name = col[0];
            m.layer = col[1];
            if (col[2] != "-") {
                m.deps = split(col[2], ',');
            }
            m.roots = split(col[3], ',');
            m.manifestLine = n;
            if (layerRank(m.layer) > 4) {
                add("manifest", mf, n, "unknown layer '" + m.layer + "' of module " + m.name);
                continue;
            }
            if (m.roots.empty()) {
                add("manifest", mf, n, "module " + m.name + " has no source roots");
                continue;
            }
            m.dir = fs::path(m.roots.front()).parent_path().generic_string();
            if (!fs::is_directory(cfg_.root / m.dir)) {
                add("manifest", mf, n,
                    "module directory " + m.dir + " of " + m.name + " does not exist");
                continue;
            }
            modules_.push_back(m);
        }
    }

    // §6.4: every file under the module folder, in every subfolder; tests/, tests/doubles/ and
    // compile_fail/ are test code of the module (same rules).
    void scanSources(const Module& m) {
        std::vector<fs::path> files;
        for (const auto& e : fs::recursive_directory_iterator(cfg_.root / m.dir)) {
            if (e.is_regular_file() && !skipFile(e.path())) {
                files.push_back(e.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            ++files_;
            scanFile(m, f);
        }
    }

    static bool isTestCode(const Module& m, const std::string& file) {
        return startsWith(file, m.dir + "/tests/") || startsWith(file, m.dir + "/compile_fail/");
    }

    void scanFile(const Module& m, const fs::path& file) {
        const std::string name = rel(cfg_.root, file);
        if (file.extension() == ".mm" && m.name != "platform_apple") {
            add("AR-4", name, 1,
                "Objective-C++ file outside platform_apple (module " + m.name + ")");
        }
        int n = 0;
        for (const auto& line : readLines(file)) {
            ++n;
            std::smatch inc;
            if (std::regex_search(line, inc, kInclude)) {
                checkInclude(m, name, n, inc[2].str(), inc[1].str() == "\"");
            }
            std::smatch cond;
            if (m.pure() && std::regex_search(line, cond, kCondition)) {
                add("AR-6", name, n,
                    "conditional compilation on " + cond[2].str() + " in pure module " + m.name);
            }
        }
    }

    const Module* find(const std::string& name) const {
        for (const auto& m : modules_) {
            if (m.name == name) {
                return &m;
            }
        }
        return nullptr;
    }

    bool allowedDep(const Module& m, const std::string& x) const {
        return x == m.name || std::find(m.deps.begin(), m.deps.end(), x) != m.deps.end();
    }

    // AR-1 for an include that reaches a file of another module by path.
    bool checkReach(const Module& m, const std::string& file, int line, const std::string& path,
                    const std::string& resolved) {
        for (const auto& x : modules_) {
            if (x.name == m.name || !startsWith(resolved, x.dir + "/")) {
                continue;
            }
            const std::string sub = resolved.substr(x.dir.size() + 1);
            if (!allowedDep(m, x.name)) {
                add("AR-1", file, line,
                    m.name + " includes \"" + path + "\" of " + x.name +
                        ", which is not in its matrix row");
            } else if (!startsWith(sub, "include/") &&
                       !(isTestCode(m, file) && startsWith(sub, "tests/doubles/"))) {
                add("AR-1", file, line,
                    m.name + " includes \"" + path + "\", inside " + x.name + "/" +
                        sub.substr(0, sub.find('/')) + "/, which is not public");
            }
            return true;
        }
        return false;
    }

    void checkInclude(const Module& m, const std::string& file, int line, const std::string& raw,
                      bool quoted) {
        // normalise: "./x", "a/../b" and the like
        const std::string path = fs::path(raw).lexically_normal().generic_string();
        const auto parts = components(path);
        std::smatch ms;
        static const std::regex own(R"(^ms/([^/]+)/)");
        if (std::regex_search(path, ms, own)) {
            const std::string x = ms[1].str();
            if (!allowedDep(m, x)) {
                add("AR-1", file, line,
                    m.name + " includes <" + raw + ">, but " + x + " is not in its matrix row");
            }
        } else {
            if (fs::path(path).is_absolute()) {
                checkReach(m, file, line, raw,
                           fs::path(path).lexically_relative(cfg_.root).generic_string());
            } else if (startsWith(path, "..")) {
                resolveUp(m, file, line, raw, path, quoted);
            } else if (!resolvesInOwnModule(m, file, path)) {
                checkDoubles(m, file, line, path);
            }
        }
        const bool juce =
            std::any_of(parts.begin(), parts.end(),
                        [](const std::string& c) { return startsWith(c, "juce_"); }) ||
            (!parts.empty() && parts.back() == "JuceHeader.h");
        if (juce && m.pure()) {
            add("AR-2", file, line, "JUCE include <" + raw + "> in pure module " + m.name);
        }
        for (const auto& gui : kGuiJuce) {
            const bool hit = std::any_of(parts.begin(), parts.end(),
                                         [&](const std::string& c) { return startsWith(c, gui); });
            if (hit && m.name != "ui_juce" && m.name != "app") {
                add("AR-3", file, line, "JUCE GUI module include <" + raw + "> in " + m.name);
                break;
            }
        }
        const std::string lp = lower(path);
        const auto lparts = components(lp);
        if (m.pure()) {
            for (const auto& h : kOsHeaders) {
                const bool dirEntry = h.back() == '/';
                const std::string key = dirEntry ? h.substr(0, h.size() - 1) : h;
                // a framework header is <Framework/Header.h>: only the first component counts
                // (<ms/foundation/..> is ours); a plain header is matched by its file name
                const bool hit =
                    dirEntry ? (lparts.size() > 1 && lparts[0] == key) : lparts.back() == key;
                if (hit) {
                    add("AR-4", file, line, "OS header <" + raw + "> in pure module " + m.name);
                }
            }
        } else if (m.name != "platform_apple" && lparts.size() > 1 && lparts[0] == "coremidi") {
            add("AR-4", file, line,
                "CoreMIDI header <" + raw + "> outside platform_apple (module " + m.name + ")");
        }
        if (std::find(parts.begin(), parts.end(), "nlohmann") != parts.end() &&
            !startsWith(file, "modules/storage/src/")) {
            add("AR-5", file, line, "nlohmann include <" + raw + "> outside modules/storage/src/");
        }
    }

    // A "../x" include is judged by the file the compiler finds, in its search order: the including
    // file's folder (quoted form), then the include roots the module sees (its own and the public
    // include and doubles folders of every module, which transitive linking makes visible).
    void resolveUp(const Module& m, const std::string& file, int line, const std::string& raw,
                   const std::string& path, bool quoted) {
        const auto norm = [&](const fs::path& base) {
            return (base / path).lexically_normal().generic_string();
        };
        if (quoted) {
            const std::string c = norm(fs::path(file).parent_path());
            if (checkReach(m, file, line, raw, c) || fs::exists(cfg_.root / c)) {
                return;
            }
        }
        std::vector<std::string> roots{m.dir + "/include", m.dir + "/src"};
        if (isTestCode(m, file)) {
            roots.push_back(m.dir + "/tests/doubles");
        }
        for (const auto& x : modules_) {
            if (x.name != m.name) {
                roots.push_back(x.dir + "/include");
                roots.push_back(x.dir + "/tests/doubles");
            }
        }
        for (const auto& r : roots) {
            const std::string c = norm(r);
            if (fs::exists(cfg_.root / c)) {
                checkReach(m, file, line, raw, c);
                return;
            }
        }
    }

    bool resolvesInOwnModule(const Module& m, const std::string& file,
                             const std::string& path) const {
        for (const fs::path& base : std::initializer_list<fs::path>{
                 fs::path(file).parent_path(), fs::path(m.dir) / "include", fs::path(m.dir) / "src",
                 fs::path(m.dir) / "tests/doubles"}) {
            if (fs::exists(cfg_.root / base / path)) {
                return true;
            }
        }
        return false;
    }

    // A plain name found in another module's tests/doubles/ (reached through ms_<dep>_doubles) is
    // allowed in test code for a module of the matrix row only.
    void checkDoubles(const Module& m, const std::string& file, int line, const std::string& path) {
        for (const auto& x : modules_) {
            if (x.name == m.name || !fs::exists(cfg_.root / x.dir / "tests/doubles" / path)) {
                continue;
            }
            if (!allowedDep(m, x.name) || !isTestCode(m, file)) {
                add("AR-1", file, line,
                    m.name + " includes \"" + path + "\" from the doubles of " + x.name +
                        ", not allowed here");
            }
            return;
        }
    }

    void checkTests(const Module& m) {
        if (m.layer == "composition") {
            return;  // AR-10: the composition layer is tested in tests/integration/ (§6.4, §15.6)
        }
        const fs::path dir = cfg_.root / m.dir / "tests";
        bool found = false;
        if (fs::is_directory(dir)) {
            for (const auto& e : fs::recursive_directory_iterator(dir)) {
                const std::string r = rel(dir, e.path());
                found = found || (e.is_regular_file() && e.path().extension() == ".cpp" &&
                                  !startsWith(r, "doubles/"));
            }
        }
        if (!found) {
            add("AR-10", rel(cfg_.root, cfg_.manifest), m.manifestLine,
                "module " + m.name + " has no tests/ folder with a test file");
        }
    }

    void checkGraph() {
        const std::string file = rel(cfg_.root, cfg_.manifest);
        // AR-8: edges point to the same or an inner layer
        for (const auto& m : modules_) {
            for (const auto& d : m.deps) {
                const Module* t = find(d);
                if (t && layerRank(t->layer) > layerRank(m.layer)) {
                    add("AR-8", file, m.manifestLine,
                        m.name + " (" + m.layer + ") depends on " + d + " (" + t->layer +
                            "), an outer layer");
                }
            }
        }
        // AR-8: acyclic; one violation per back edge
        std::map<std::string, int> colour;  // 0 new, 1 on the stack, 2 done
        std::function<void(const Module&)> visit = [&](const Module& m) {
            colour[m.name] = 1;
            for (const auto& d : m.deps) {
                const Module* t = find(d);
                if (!t) {
                    continue;
                }
                if (colour[d] == 1) {
                    add("AR-8", file, m.manifestLine, "dependency cycle: " + m.name + " -> " + d);
                } else if (colour[d] == 0) {
                    visit(*t);
                }
            }
            colour[m.name] = 2;
        };
        for (const auto& m : modules_) {
            if (colour[m.name] == 0) {
                visit(m);
            }
        }
        // AR-7: midi, routing and midi_juce never reach presentation or ui_juce
        for (const char* start : {"midi", "routing", "midi_juce"}) {
            const Module* s = find(start);
            if (!s) {
                continue;
            }
            std::set<std::string> seen{s->name};
            std::vector<const Module*> todo{s};
            while (!todo.empty()) {
                const Module* m = todo.back();
                todo.pop_back();
                for (const auto& d : m->deps) {
                    if (d == "presentation" || d == "ui_juce") {
                        add("AR-7", file, s->manifestLine,
                            std::string(start) + " has a path to " + d + " (via " + m->name + ")");
                    }
                    const Module* t = find(d);
                    if (t != nullptr && seen.insert(d).second) {
                        todo.push_back(t);
                    }
                }
            }
        }
    }

    // AR-9 (§6.4): every listed port has a contract suite header, a double, and a test case
    // "contract.<Port>: <Class>" for every class that derives from it.
    void checkPorts() {
        std::vector<std::pair<std::string, int>> ports;
        int n = 0;
        for (const auto& l : readLines(cfg_.ports)) {
            ++n;
            if (!l.empty()) {
                ports.emplace_back(l, n);
            }
        }
        if (ports.empty()) {
            return;
        }
        std::vector<ClassHead> heads;
        std::map<std::string, std::string> testText;  // per module: code of its .cpp and .mm files
        for (const auto& m : modules_) {
            collectPortSources(m, heads, testText[m.name]);
        }
        const std::string portsFile = rel(cfg_.root, cfg_.ports);
        for (const auto& [port, line] : ports) {
            if (!fs::exists(cfg_.root / "tests/contract" / (port + "Contract.h"))) {
                add("AR-9", portsFile, line,
                    "port " + port + " has no tests/contract/" + port + "Contract.h");
            }
            const auto isPort = [&](const std::string& name) {
                return std::any_of(ports.begin(), ports.end(),
                                   [&](const auto& p) { return p.first == name; });
            };
            bool hasDouble = false;
            for (const auto& h : heads) {
                if (!h.hasBase(port) || isPort(h.name)) {
                    continue;
                }
                hasDouble = hasDouble || h.isDouble;
                if (testText[h.module].find("\"contract." + port + ": " + h.name + "\"") ==
                    std::string::npos) {
                    add("AR-9", h.file, h.line,
                        "class " + h.name + " implements " + port +
                            " but no test case \"contract." + port + ": " + h.name +
                            "\" runs its contract suite");
                }
            }
            if (!hasDouble) {
                add("AR-9", portsFile, line,
                    "port " + port +
                        " has no double (a class under a module's tests/doubles/ "
                        "that derives from it)");
            }
        }
    }

    // Class heads of the non-test files and of tests/doubles/, and the code of every test source.
    void collectPortSources(const Module& m, std::vector<ClassHead>& heads, std::string& testText) {
        std::vector<fs::path> files;
        for (const auto& e : fs::recursive_directory_iterator(cfg_.root / m.dir)) {
            if (e.is_regular_file() && !skipFile(e.path())) {
                files.push_back(e.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            const std::string name = rel(cfg_.root, f);
            const std::string code = stripComments(readLines(f));
            const bool isDouble = startsWith(name, m.dir + "/tests/doubles/");
            if (f.extension() == ".cpp" || f.extension() == ".mm") {
                testText += code;
                testText += '\n';
            }
            if (isDouble || !isTestCode(m, name)) {
                findClassHeads(code, name, m.name, isDouble, heads);
            }
        }
    }

    const Config& cfg_;
    Stats* stats_;
    int files_ = 0;
    std::vector<Module> modules_;
    std::vector<Violation> out_;
};

}  // namespace

std::vector<Violation> scan(const Config& config, Stats* stats) {
    return Scanner(config, stats).run();
}

}  // namespace ms::archtest
