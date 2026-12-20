#include "ArchitectureScan.h"

#include <algorithm>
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
    bool pure() const { return layer == "domain" || layer == "application_logic" || layer == "presentation"; }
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
        lines.push_back(l);
    }
    return lines;
}

std::string rel(const fs::path& root, const fs::path& p) {
    return p.lexically_relative(root).generic_string();
}

bool startsWith(const std::string& s, const std::string& prefix) {
    return s.rfind(prefix, 0) == 0;
}

// Inner layers first; an edge may point to the same or a smaller rank (AR-8).
int layerRank(const std::string& layer) {
    static const std::vector<std::string> order{"domain", "application_logic", "presentation", "adapter",
                                                "composition"};
    return static_cast<int>(std::find(order.begin(), order.end(), layer) - order.begin());
}

const std::vector<std::string> kGuiJuce{"juce_graphics", "juce_gui_basics", "juce_gui_extra", "juce_audio_utils",
                                        "juce_opengl"};
const std::vector<std::string> kOsHeaders{"CoreMIDI/", "Foundation/", "UIKit/", "AppKit/", "CoreAudioKit/",
                                          "windows.h",  "unistd.h",    "pthread.h", "dispatch/"};
// ponytail: line scanner, block comments are not recognised; add a comment stripper if a false positive appears
const std::regex kInclude(R"(^\s*#\s*include\s*[<"]([^>"]+)[>"])");
const std::regex kCondition(
    R"(^\s*#\s*(if|ifdef|ifndef|elif)\b.*\b(__APPLE__|_WIN32|_MSC_VER|__ANDROID__|__linux__|TARGET_OS_\w+|JUCE_\w+))");

bool isSourceFile(const fs::path& p) {
    static const std::set<std::string> ext{".h", ".hpp", ".hh", ".inl", ".cpp", ".cc", ".mm", ".m"};
    return ext.count(p.extension().string()) != 0;
}

class Scanner {
public:
    explicit Scanner(const Config& c) : cfg_(c) {}

    std::vector<Violation> run() {
        readManifest();
        for (const auto& m : modules_) {
            scanSources(m);
            checkTests(m);
        }
        checkGraph();
        checkPorts();
        return out_;
    }

private:
    void add(const std::string& rule, const std::string& file, int line, const std::string& msg) {
        out_.push_back(Violation{rule, file, line, msg});
    }

    void readManifest() {
        int n = 0;
        for (const auto& l : readLines(cfg_.manifest)) {
            ++n;
            const auto col = split(l, ' ');
            if (col.size() != 4) {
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
            modules_.push_back(m);
        }
    }

    void scanSources(const Module& m) {
        for (const auto& r : m.roots) {
            const fs::path dir = cfg_.root / r;
            if (!fs::exists(dir)) {
                continue;
            }
            std::vector<fs::path> files;
            for (const auto& e : fs::recursive_directory_iterator(dir)) {
                if (e.is_regular_file() && isSourceFile(e.path())) {
                    files.push_back(e.path());
                }
            }
            std::sort(files.begin(), files.end());
            for (const auto& f : files) {
                scanFile(m, f);
            }
        }
    }

    void scanFile(const Module& m, const fs::path& file) {
        const std::string name = rel(cfg_.root, file);
        if (file.extension() == ".mm" && m.name != "platform_apple") {
            add("AR-4", name, 1, "Objective-C++ file outside platform_apple (module " + m.name + ")");
        }
        int n = 0;
        for (const auto& line : readLines(file)) {
            ++n;
            std::smatch inc;
            if (std::regex_search(line, inc, kInclude)) {
                checkInclude(m, name, n, inc[1].str());
            }
            std::smatch cond;
            if (m.pure() && std::regex_search(line, cond, kCondition)) {
                add("AR-6", name, n, "conditional compilation on " + cond[2].str() + " in pure module " + m.name);
            }
        }
    }

    void checkInclude(const Module& m, const std::string& file, int line, const std::string& path) {
        std::smatch ms;
        static const std::regex own(R"(^ms/([^/]+)/)");
        if (std::regex_search(path, ms, own)) {
            const std::string x = ms[1].str();
            if (x != m.name && std::find(m.deps.begin(), m.deps.end(), x) == m.deps.end()) {
                add("AR-1", file, line, m.name + " includes <" + path + ">, but " + x + " is not in its matrix row");
            }
        }
        const bool juce = startsWith(path, "juce_") || path == "JuceHeader.h" || path.find("/JuceHeader.h") != std::string::npos;
        if (juce && m.pure()) {
            add("AR-2", file, line, "JUCE include <" + path + "> in pure module " + m.name);
        }
        for (const auto& gui : kGuiJuce) {
            if (startsWith(path, gui) && m.name != "ui_juce" && m.name != "app") {
                add("AR-3", file, line, "JUCE GUI module include <" + path + "> in " + m.name);
            }
        }
        if (m.pure()) {
            for (const auto& h : kOsHeaders) {
                if (startsWith(path, h)) {
                    add("AR-4", file, line, "OS header <" + path + "> in pure module " + m.name);
                }
            }
        } else if (startsWith(path, "CoreMIDI/") && m.name != "platform_apple") {
            add("AR-4", file, line, "CoreMIDI header <" + path + "> outside platform_apple (module " + m.name + ")");
        }
        if (startsWith(path, "nlohmann/") && !startsWith(file, "modules/storage/src/")) {
            add("AR-5", file, line, "nlohmann include <" + path + "> outside modules/storage/src/");
        }
    }

    void checkTests(const Module& m) {
        // the module directory is the parent of its first source root (include/ or src/)
        const fs::path dir = cfg_.root / fs::path(m.roots.front()).parent_path() / "tests";
        bool found = false;
        if (fs::is_directory(dir)) {
            for (const auto& e : fs::recursive_directory_iterator(dir)) {
                const std::string r = rel(dir, e.path());
                found = found || (e.is_regular_file() && e.path().extension() == ".cpp" && !startsWith(r, "doubles/"));
            }
        }
        if (!found) {
            add("AR-10", rel(cfg_.root, cfg_.manifest), m.manifestLine, "module " + m.name + " has no tests/ folder with a test file");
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

    void checkGraph() {
        const std::string file = rel(cfg_.root, cfg_.manifest);
        // AR-8: edges point to the same or an inner layer
        for (const auto& m : modules_) {
            for (const auto& d : m.deps) {
                const Module* t = find(d);
                if (t && layerRank(t->layer) > layerRank(m.layer)) {
                    add("AR-8", file, m.manifestLine, m.name + " (" + m.layer + ") depends on " + d + " (" + t->layer + "), an outer layer");
                }
            }
        }
        // AR-8: acyclic; one violation per back edge
        std::map<std::string, int> colour; // 0 new, 1 on the stack, 2 done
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
                        add("AR-7", file, s->manifestLine, std::string(start) + " has a path to " + d + " (via " + m->name + ")");
                    }
                    const Module* t = find(d);
                    if (t && seen.insert(d).second) {
                        todo.push_back(t);
                    }
                }
            }
        }
    }

    void checkPorts() {
        int n = 0;
        for (const auto& l : readLines(cfg_.ports)) {
            ++n;
            if (l.empty()) {
                continue;
            }
            if (!fs::exists(cfg_.root / "tests/contract" / (l + "Contract.h"))) {
                add("AR-9", rel(cfg_.root, cfg_.ports), n, "port " + l + " has no tests/contract/" + l + "Contract.h");
            }
        }
    }

    const Config& cfg_;
    std::vector<Module> modules_;
    std::vector<Violation> out_;
};

} // namespace

std::vector<Violation> scan(const Config& config) {
    return Scanner(config).run();
}

} // namespace ms::archtest
