#include "ms/foundation/Error.h"

#include <algorithm>

namespace ms::foundation {

bool hasErrors(const std::vector<ValidationIssue>& issues) noexcept {
    return std::any_of(issues.begin(), issues.end(),
                       [](const ValidationIssue& i) { return i.severity == IssueSeverity::error; });
}

}  // namespace ms::foundation
