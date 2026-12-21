#include "ArchitectureScan.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace {

using ms::archtest::Config;
using ms::archtest::scan;
using ms::archtest::Violation;
namespace fs = std::filesystem;

std::vector<Violation> scanFixture(const std::string& name, ms::archtest::Stats* stats = nullptr) {
    const fs::path root = fs::path(MS_FIXTURES_DIR) / name;
    return scan(Config{root, root / "manifest.txt", root / "ports.txt"}, stats);
}

// A fixture breaks exactly one rule exactly once: the message names file, line and rule id.
void requireOnly(const std::string& fixture, const std::string& rule, const std::string& file,
                 int line) {
    INFO("fixture " << fixture);
    const auto violations = scanFixture(fixture);
    REQUIRE(violations.size() == 1);
    CHECK(violations[0].rule == rule);
    CHECK(violations[0].file == file);
    CHECK(violations[0].line == line);
    CHECK(violations[0].text().rfind(file + ":" + std::to_string(line) + ": " + rule + ": ", 0) ==
          0);
}

}  // namespace

TEST_CASE("AR-1 reports an include outside the matrix row", "[architecture][AR-1]") {
    requireOnly("ar1", "AR-1", "modules/midi/src/B.cpp", 2);
    // also found in test code and doubles, through relative, ./ and double paths (§6.4)
    requireOnly("ar1_tests", "AR-1", "modules/midi/tests/T.cpp", 1);
    requireOnly("ar1_reach_src", "AR-1", "modules/midi/src/B.cpp", 1);
    requireOnly("ar1_reach_module", "AR-1", "modules/midi/src/B.cpp", 1);
    requireOnly("ar1_dotslash", "AR-1", "modules/midi/src/B.cpp", 1);
    requireOnly("ar1_doubles", "AR-1", "modules/midi/tests/T.cpp", 1);
    // through the public include directory of a dependency into its src/ (angle form)
    requireOnly("ar1_angle_src", "AR-1", "modules/midi/include/ms/midi/B.h", 2);
    requireOnly("ar1_angle_module", "AR-1", "modules/midi/include/ms/midi/B.h", 2);
}

TEST_CASE("AR-2 reports a JUCE include in a pure module", "[architecture][AR-2]") {
    requireOnly("ar2", "AR-2", "modules/foundation/include/ms/foundation/A.h", 2);
    requireOnly("ar2_doubles", "AR-2", "modules/midi/tests/doubles/D.h", 2);
    requireOnly("ar2_ipp", "AR-2", "modules/foundation/include/ms/foundation/A.ipp", 1);
    requireOnly("ar2_noext", "AR-2", "modules/foundation/include/ms/foundation/Impl", 1);
}

TEST_CASE("AR-3 reports a JUCE GUI module outside ui_juce and app", "[architecture][AR-3]") {
    requireOnly("ar3", "AR-3", "adapters/midi_juce/src/J.cpp", 2);
    requireOnly("ar3_path", "AR-3", "adapters/midi_juce/src/J.cpp", 2);
}

TEST_CASE("AR-4 reports an OS header in a pure module and a .mm file outside platform_apple",
          "[architecture][AR-4]") {
    requireOnly("ar4", "AR-4", "modules/foundation/include/ms/foundation/A.h", 3);
    requireOnly("ar4_mm", "AR-4", "adapters/midi_juce/src/X.mm", 1);
    requireOnly("ar4_mm_app", "AR-4", "app/src/X.mm", 1);
    requireOnly("ar4_case", "AR-4", "modules/foundation/include/ms/foundation/A.h", 3);
    requireOnly("ar4_coremidi", "AR-4", "adapters/midi_juce/src/J.cpp", 1);
}

TEST_CASE("AR-5 reports nlohmann outside storage src", "[architecture][AR-5]") {
    requireOnly("ar5", "AR-5", "adapters/midi_juce/src/J.cpp", 2);
    requireOnly("ar5_path", "AR-5", "adapters/midi_juce/src/J.cpp", 2);
    requireOnly("ar5_app", "AR-5", "app/src/A.cpp", 2);  // app is scanned like a module
}

TEST_CASE("AR-6 reports platform conditional compilation in a pure module",
          "[architecture][AR-6]") {
    requireOnly("ar6", "AR-6", "modules/foundation/include/ms/foundation/A.h", 3);
    requireOnly("ar6_compile_fail", "AR-6", "modules/foundation/compile_fail/x.cpp", 2);
}

TEST_CASE("AR-7 reports a path from midi_juce to ui_juce", "[architecture][AR-7]") {
    requireOnly("ar7", "AR-7", "manifest.txt", 3);
    requireOnly("ar7_transitive", "AR-7", "manifest.txt", 3);
}

TEST_CASE("AR-8 reports a cycle and an edge to an outer layer", "[architecture][AR-8]") {
    requireOnly("ar8", "AR-8", "manifest.txt", 3);
    requireOnly("ar8_outward", "AR-8", "manifest.txt", 2);
}

TEST_CASE("AR-9 reports a port without a contract suite", "[architecture][AR-9]") {
    requireOnly("ar9", "AR-9", "ports.txt", 1);
}

TEST_CASE("AR-9 reports a port without a double", "[architecture][AR-9]") {
    requireOnly("ar9_nodouble", "AR-9", "ports.txt", 1);
    // a fake local to one test file is not a double
    requireOnly("ar9_localfake", "AR-9", "ports.txt", 1);
}

TEST_CASE("AR-9 reports an implementation whose contract suite is not run",
          "[architecture][AR-9]") {
    // the double has no test case "contract.Clock: FakeClock"
    requireOnly("ar9_norun", "AR-9", "modules/foundation/tests/doubles/FakeClock.h", 3);
    // a real implementation (two-line head, private base) has none
    requireOnly("ar9_realnorun", "AR-9", "modules/foundation/src/RealClock.h", 4);
}

TEST_CASE("AR-9 recognises a qualified class name", "[architecture][AR-9]") {
    requireOnly("ar9_qualified", "AR-9", "modules/foundation/src/Outer.h", 4);
}

TEST_CASE("AR-9 scans on after a raw string literal", "[architecture][AR-9]") {
    requireOnly("ar9_rawstring", "AR-9", "modules/foundation/src/Real.h", 7);
}

TEST_CASE("AR-9 looks for the run in the module of the class", "[architecture][AR-9]") {
    requireOnly("ar9_samename", "AR-9", "modules/midi/tests/doubles/FakeClock.h", 3);
}

TEST_CASE("AR-10 reports a module without tests", "[architecture][AR-10]") {
    requireOnly("ar10", "AR-10", "manifest.txt", 2);
    // only the composition layer is exempt (its tests are in tests/integration/)
    requireOnly("ar10_adapter", "AR-10", "manifest.txt", 2);
    CHECK(scanFixture("ar10_composition").empty());
}

TEST_CASE("Clean fixture passes every rule", "[architecture][clean]") {
    for (const char* fixture : {"clean", "clean_crlf"}) {  // the second has Windows line endings
        INFO("fixture " << fixture);
        ms::archtest::Stats stats;
        const auto violations = scanFixture(fixture, &stats);
        for (const auto& v : violations) {
            UNSCOPED_INFO(v.text());
        }
        CHECK(violations.empty());
        CHECK(stats.modules == 7);
        CHECK(stats.files > 15);
    }
}

TEST_CASE("A header that shares its name with a double of another module is not a violation",
          "[architecture][AR-1]") {
    CHECK(scanFixture("same_name_double").empty());
}

TEST_CASE("A manifest that cannot be read is reported, not skipped", "[architecture][manifest]") {
    requireOnly("manifest_columns", "manifest", "manifest.txt", 2);
    requireOnly("manifest_layer", "manifest", "manifest.txt", 2);
    requireOnly("manifest_dir", "manifest", "manifest.txt", 2);
}

TEST_CASE("Windows line endings do not hide a violation", "[architecture][manifest]") {
    requireOnly("ar1_crlf", "AR-1", "modules/midi/src/B.cpp", 2);
}

TEST_CASE("A scan without a module or a file is visible in the statistics",
          "[architecture][manifest]") {
    ms::archtest::Stats stats;
    CHECK(scanFixture("noscan", &stats).empty());
    CHECK(stats.modules == 0);
    CHECK(stats.files == 0);
}

TEST_CASE("The repository passes every rule", "[architecture][repository]") {
    const fs::path root = MS_SOURCE_DIR;
    REQUIRE(fs::exists(MS_MANIFEST));
    ms::archtest::Stats stats;
    const auto violations =
        scan(Config{root, MS_MANIFEST, root / "tests/architecture/ports.txt"}, &stats);
    for (const auto& v : violations) {
        UNSCOPED_INFO(v.text());
    }
    CHECK(violations.empty());
    CHECK(stats.modules >= 1);  // a scan that saw nothing proves nothing
    CHECK(stats.files >= 1);
}
