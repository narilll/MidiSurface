#pragma once

#include <string>
#include <vector>

namespace ms::foundation {

// ARCHITECTURE.md §11. Closed set: extending it is a reviewed change.
enum class ErrorCategory { validation, io, midi, unsupported };

enum class IssueSeverity { error, warning };

// DATA_MODEL.md §11.1: `code` is a stable E_* / W_* code, `path` a JSON Pointer.
struct ValidationIssue {
    IssueSeverity severity{};
    std::string code;
    std::string path;
    std::string message;
};

struct Error {
    ErrorCategory category;
    std::string code;     // an E_* code from DATA_MODEL.md §11.2, or a dotted id such as
                          // storage.io.write_failed
    std::string message;  // developer English
    std::string path;     // JSON Pointer or other locator; may be empty
    std::vector<ValidationIssue> issues;
};

// True when at least one issue has error severity; warnings never block (REQ-DATA-026).
[[nodiscard]] bool hasErrors(const std::vector<ValidationIssue>& issues) noexcept;

}  // namespace ms::foundation
