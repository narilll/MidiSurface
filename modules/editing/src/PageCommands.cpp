#include "ms/editing/Commands.h"

#include <utility>

namespace ms::editing {

namespace {

// ponytail: contract stub, R2-03 replaces it
foundation::Error notImplemented() {
    return foundation::Error{
        foundation::ErrorCategory::unsupported, "stub.not_implemented", "contract stub", "", {}};
}

}  // namespace

AddPageCommand::AddPageCommand(model::PageId id, std::string name)
    : id_(std::move(id)), name_(std::move(name)) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> AddPageCommand::apply(const model::Project& /*p*/) const {
    return notImplemented();
}

RenamePageCommand::RenamePageCommand(model::PageId page, std::string name)
    : page_(std::move(page)), name_(std::move(name)) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> RenamePageCommand::apply(const model::Project& /*p*/) const {
    return notImplemented();
}

MovePageCommand::MovePageCommand(model::PageId page, std::size_t toIndex)
    : page_(std::move(page)), toIndex_(toIndex) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> MovePageCommand::apply(const model::Project& /*p*/) const {
    static_cast<void>(toIndex_);
    return notImplemented();
}

DeletePageCommand::DeletePageCommand(model::PageId page) : page_(std::move(page)) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> DeletePageCommand::apply(const model::Project& /*p*/) const {
    return notImplemented();
}

SetGridCommand::SetGridCommand(model::LayoutVariantId variant, model::GridSpec grid)
    : variant_(std::move(variant)), grid_(grid) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> SetGridCommand::apply(const model::Project& /*p*/) const {
    return notImplemented();
}

SetFitCommand::SetFitCommand(model::LayoutVariantId variant, model::FitMode fit)
    : variant_(std::move(variant)), fit_(fit) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> SetFitCommand::apply(const model::Project& /*p*/) const {
    static_cast<void>(fit_);
    return notImplemented();
}

RenameProjectCommand::RenameProjectCommand(std::string name) : name_(std::move(name)) {}
// ponytail: contract stub, R2-03 replaces it
foundation::Result<model::Project> RenameProjectCommand::apply(const model::Project& /*p*/) const {
    return notImplemented();
}

}  // namespace ms::editing
