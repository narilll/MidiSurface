#include "FacadeImpl.h"

#include "ms/application/AppFacade.h"

namespace ms::application {

namespace {

// ponytail: contract stub, R2-05 replaces it
foundation::Error notImplemented() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

}  // namespace

// ponytail: contract stub, R2-05 replaces it
foundation::Result<void> AppFacade::renameProject(const model::ProjectId& /*id*/,
                                                  std::string /*name*/) {
    return notImplemented();
}

// ponytail: contract stub, R2-05 replaces it
foundation::Result<model::ProjectId> AppFacade::duplicateProject(const model::ProjectId& /*id*/) {
    return notImplemented();
}

// ponytail: contract stub, R2-05 replaces it
foundation::Result<ImportResult> AppFacade::importProject(std::string_view /*json*/,
                                                          ImportMode /*mode*/) {
    return notImplemented();
}

// ponytail: contract stub, R2-05 replaces it
foundation::Result<std::string> AppFacade::exportProject(const model::ProjectId& /*id*/) {
    return notImplemented();
}

}  // namespace ms::application
