#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace ms::editing {

namespace {

foundation::Error fail(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::validation, std::move(code), std::move(message), "", {}};
}

// Trims ASCII whitespace; length in UTF-8 code points (continuation bytes not counted).
foundation::Result<std::string> checkedName(const std::string& raw, std::size_t maxChars) {
    const auto isSpace = [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); };
    auto b = std::find_if_not(raw.begin(), raw.end(), isSpace);
    auto e = std::find_if_not(raw.rbegin(), std::make_reverse_iterator(b), isSpace).base();
    std::string name{b, e};
    const auto chars = static_cast<std::size_t>(std::count_if(name.begin(), name.end(), [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    }));
    if (chars < 1 || chars > maxChars) {
        return fail("E_LENGTH", "name must have 1-" + std::to_string(maxChars) + " characters");
    }
    return name;
}

foundation::Error unknownPage(const model::PageId& id) {
    return fail("edit.unknown_page", "no page '" + id.value() + "'");
}

std::vector<model::Page>::iterator findPage(model::Project& p, const model::PageId& id) {
    return std::find_if(p.pages.begin(), p.pages.end(),
                        [&](const auto& pg) { return pg.id == id; });
}

foundation::Result<std::size_t> variantIndex(const model::Project& p,
                                             const model::LayoutVariantId& id) {
    const auto it = std::find_if(p.layoutVariants.begin(), p.layoutVariants.end(),
                                 [&](const auto& v) { return v.id == id; });
    if (it == p.layoutVariants.end()) {
        return fail("edit.unknown_variant", "no layout variant '" + id.value() + "'");
    }
    return static_cast<std::size_t>(it - p.layoutVariants.begin());
}

}  // namespace

AddPageCommand::AddPageCommand(model::PageId id, std::string name)
    : id_(std::move(id)), name_(std::move(name)) {}
foundation::Result<model::Project> AddPageCommand::apply(const model::Project& p) const {
    auto name = checkedName(name_, 64);
    if (!name.ok()) {
        return name.error();
    }
    model::Project out = p;
    if (findPage(out, id_) != out.pages.end()) {
        return fail("edit.duplicate_page", "page '" + id_.value() + "' exists");
    }
    model::Page page;
    page.id = id_;
    page.name = std::move(name).value();
    for (const auto& v : p.layoutVariants) {
        page.layouts.emplace_back(v.id, model::PageLayout{});
    }
    out.pages.push_back(std::move(page));
    return out;
}

RenamePageCommand::RenamePageCommand(model::PageId page, std::string name)
    : page_(std::move(page)), name_(std::move(name)) {}
foundation::Result<model::Project> RenamePageCommand::apply(const model::Project& p) const {
    auto name = checkedName(name_, 64);
    if (!name.ok()) {
        return name.error();
    }
    model::Project out = p;
    const auto it = findPage(out, page_);
    if (it == out.pages.end()) {
        return unknownPage(page_);
    }
    it->name = std::move(name).value();
    return out;
}

SetPageBackgroundCommand::SetPageBackgroundCommand(model::PageId page,
                                                   model::PageBackground background)
    : page_(std::move(page)), background_(std::move(background)) {}
foundation::Result<model::Project> SetPageBackgroundCommand::apply(const model::Project& p) const {
    const auto isHex = [](const std::string& c) {
        return c.size() == 7 && c[0] == '#' &&
               std::all_of(c.begin() + 1, c.end(),
                           [](unsigned char ch) { return std::isxdigit(ch) != 0; });
    };
    if (background_.color && !isHex(*background_.color)) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_PATTERN", "colour must be #RRGGBB", "", {}};
    }
    if (!(background_.dim >= 0.0 && background_.dim <= 1.0)) {
        return foundation::Error{
            foundation::ErrorCategory::validation, "E_RANGE", "dim must be 0 to 1", "", {}};
    }
    model::Project out = p;
    const auto it = findPage(out, page_);
    if (it == out.pages.end()) {
        return unknownPage(page_);
    }
    it->background = background_;
    if (it->background.color) {  // canonical upper case
        for (auto& ch : *it->background.color) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }
    return out;
}

MovePageCommand::MovePageCommand(model::PageId page, std::size_t toIndex)
    : page_(std::move(page)), toIndex_(toIndex) {}
foundation::Result<model::Project> MovePageCommand::apply(const model::Project& p) const {
    model::Project out = p;
    const auto it = findPage(out, page_);
    if (it == out.pages.end()) {
        return unknownPage(page_);
    }
    model::Page page = std::move(*it);
    out.pages.erase(it);
    const auto at = std::min(toIndex_, out.pages.size());  // past the end: last
    out.pages.insert(out.pages.begin() + static_cast<std::ptrdiff_t>(at), std::move(page));
    return out;
}

DeletePageCommand::DeletePageCommand(model::PageId page) : page_(std::move(page)) {}
foundation::Result<model::Project> DeletePageCommand::apply(const model::Project& p) const {
    model::Project out = p;
    const auto it = findPage(out, page_);
    if (it == out.pages.end()) {
        return unknownPage(page_);
    }
    if (out.pages.size() == 1) {
        return fail("E_LAST_PAGE", "the last page cannot be deleted");
    }
    std::vector<model::ControlId> gone;
    for (const auto* c : model::controlsInDrawOrder(*it)) {
        gone.push_back(c->id);
    }
    out.pages.erase(it);
    return model::withoutPresetEntries(std::move(out), gone);
}

StorePresetCommand::StorePresetCommand(std::string id, std::string name,
                                       std::vector<model::PresetEntry> values)
    : id_(std::move(id)), name_(std::move(name)), values_(std::move(values)) {}
foundation::Result<model::Project> StorePresetCommand::apply(const model::Project& p) const {
    auto name = checkedName(name_, 100);
    if (!name.ok()) {
        return name.error();
    }
    const bool idOk = !id_.empty() && id_.size() <= 64 &&
                      std::all_of(id_.begin(), id_.end(), [](unsigned char c) {
                          return std::isalnum(c) != 0 || c == '_' || c == '-';
                      });
    if (!idOk) {
        return fail("E_PATTERN", "preset id must match [A-Za-z0-9_-]{1,64}");
    }
    for (std::size_t i = 0; i < values_.size(); ++i) {
        const auto& e = values_[i];
        if (e.values.empty()) {
            return fail("E_TYPE", "preset entry '" + e.control.value() + "' has no channel");
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (values_[j].control == e.control) {
                return fail("E_DUPLICATE_ID", "control '" + e.control.value() + "' appears twice");
            }
        }
        for (const auto& v : e.values) {
            if (!(v.second >= 0.0 && v.second <= 1.0)) {
                return fail("E_RANGE", "preset values are 0 to 1");
            }
        }
    }
    model::Project out = p;
    model::Preset preset{id_, std::move(name).value(), values_};
    const auto it = std::find_if(out.presets.begin(), out.presets.end(),
                                 [&](const auto& x) { return x.id == id_; });
    if (it != out.presets.end()) {
        *it = std::move(preset);
    } else if (out.presets.size() >= 256) {
        return fail("E_LIMIT", "at most 256 presets");
    } else {
        out.presets.push_back(std::move(preset));
    }
    return out;
}

DeletePresetCommand::DeletePresetCommand(std::string id) : id_(std::move(id)) {}
foundation::Result<model::Project> DeletePresetCommand::apply(const model::Project& p) const {
    model::Project out = p;
    const auto n = std::erase_if(out.presets, [&](const auto& x) { return x.id == id_; });
    if (n == 0) {
        return fail("edit.unknown_preset", "no preset '" + id_ + "'");
    }
    return out;
}

SetGridCommand::SetGridCommand(model::LayoutVariantId variant, model::GridSpec grid)
    : variant_(std::move(variant)), grid_(grid) {}
foundation::Result<model::Project> SetGridCommand::apply(const model::Project& p) const {
    const auto index = variantIndex(p, variant_);
    if (!index.ok()) {
        return index.error();
    }
    if (grid_.size != 4 && grid_.size != 8 && grid_.size != 16 && grid_.size != 24) {
        return fail("E_RANGE", "grid size must be 4, 8, 16 or 24");
    }
    model::Project out = p;
    out.layoutVariants[index.value()].grid = grid_;
    return out;
}

SetFitCommand::SetFitCommand(model::LayoutVariantId variant, model::FitMode fit)
    : variant_(std::move(variant)), fit_(fit) {}
foundation::Result<model::Project> SetFitCommand::apply(const model::Project& p) const {
    const auto index = variantIndex(p, variant_);
    if (!index.ok()) {
        return index.error();
    }
    model::Project out = p;
    out.layoutVariants[index.value()].fit = fit_;
    return out;
}

RenameProjectCommand::RenameProjectCommand(std::string name) : name_(std::move(name)) {}
foundation::Result<model::Project> RenameProjectCommand::apply(const model::Project& p) const {
    auto name = checkedName(name_, 100);
    if (!name.ok()) {
        return name.error();
    }
    model::Project out = p;
    out.meta.name = std::move(name).value();
    return out;
}

}  // namespace ms::editing
