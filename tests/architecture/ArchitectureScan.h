#pragma once
// Architecture rules AR-1 to AR-10 of ARCHITECTURE.md §6.4. Reads the manifest written by
// ms_add_module and scans the source roots it lists. Pure std::filesystem / std::regex.
#include <filesystem>
#include <string>
#include <vector>

namespace ms::archtest {

struct Violation {
    std::string rule; // "AR-1" ... "AR-10"
    std::string file; // relative to the scanned root, '/' separators
    int line = 0;
    std::string message;
    // "<file>:<line>: <rule>: <message>"
    std::string text() const;
};

struct Config {
    std::filesystem::path root;     // repository (or fixture) root
    std::filesystem::path manifest; // ms_module_manifest.txt
    std::filesystem::path ports;    // ports.txt (AR-9); a missing file means no ports
};

std::vector<Violation> scan(const Config& config);

} // namespace ms::archtest
