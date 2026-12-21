#include "ms/presentation/library/LibraryModel.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <set>
#include <type_traits>
#include <utility>

namespace ms::presentation {

namespace {

foundation::Error noSuchItem() {
    return foundation::Error{foundation::ErrorCategory::validation,
                             "presentation.library.no_such_item",
                             "no library item at that index",
                             "",
                             {}};
}

// UX-LIB-02: "Edited today, HH:MM" / "yesterday, HH:MM" / "D Mon, HH:MM" (with the year when it is
// not the current one). `iso` is "YYYY-MM-DDTHH:MM..." in UTC; unparsable text is shown as is.
// ponytail: UTC for both sides, not the device time zone; add a platform clock port if it matters.
std::string displayTime(const std::optional<std::string>& iso) {
    if (!iso) {
        return {};
    }
    int y = 0;
    unsigned m = 0;
    unsigned d = 0;
    // "YYYY-MM-DDT": fixed-width digit fields.
    const auto num = [&iso](std::size_t at, std::size_t n, auto& out) {
        out = 0;
        for (const char ch : iso->substr(at, n)) {
            if (ch < '0' || ch > '9') {
                return false;
            }
            out = (out * 10) + static_cast<std::remove_reference_t<decltype(out)>>(ch - '0');
        }
        return true;
    };
    if (iso->size() < 16 || !num(0, 4, y) || (*iso)[4] != '-' || !num(5, 2, m) ||
        (*iso)[7] != '-' || !num(8, 2, d) || (*iso)[10] != 'T') {
        return *iso;
    }
    static constexpr std::array<const char*, 12> kMonths{"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::string hhmm = iso->substr(11, 5);
    const std::chrono::year_month_day day{std::chrono::year{y}, std::chrono::month{m},
                                          std::chrono::day{d}};
    const auto today = std::chrono::year_month_day{
        std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};
    if (!day.ok()) {
        return *iso;
    }
    if (day == today) {
        return "Edited today, " + hhmm;
    }
    if (std::chrono::sys_days{day} + std::chrono::days{1} == std::chrono::sys_days{today}) {
        return "Edited yesterday, " + hhmm;
    }
    std::string out = "Edited " + std::to_string(d) + " " + kMonths.at(m - 1);
    if (day.year() != today.year()) {
        out += " " + std::to_string(y);
    }
    return out + ", " + hhmm;
}

// UX-LIB-06: 1-100 characters after trimming.
std::string trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string{text.substr(first, last - first + 1)};
}

std::size_t characters(std::string_view utf8) {
    return static_cast<std::size_t>(std::count_if(utf8.begin(), utf8.end(), [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U;
    }));
}

}  // namespace

struct LibraryModel::Impl {
    explicit Impl(application::AppFacade& f) : facade(f) {}

    application::AppFacade& facade;
    std::vector<Item> items;
    std::optional<std::string> error;

    void refresh() {
        auto list = facade.listProjects();
        if (!list.ok()) {
            error = list.error().message;
            return;
        }
        auto sorted = list.value();
        // UX-LIB-01: newest first (ISO text sorts as time); without a date last, by name.
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
            if (a.modifiedAt.has_value() != b.modifiedAt.has_value()) {
                return a.modifiedAt.has_value();
            }
            return a.modifiedAt ? *a.modifiedAt > *b.modifiedAt : a.name < b.name;
        });
        items.clear();
        for (const auto& p : sorted) {
            items.push_back({p.id, p.name, displayTime(p.modifiedAt)});
        }
    }

    // Records the error of a failed operation, clears it after a success.
    foundation::Result<void> track(foundation::Result<void> result) {
        if (result.ok()) {
            error.reset();
        } else {
            error = result.error().message;
        }
        return result;
    }

    // The same for a Result<T>; a success refreshes the list when `reload` says so.
    template <class T>
    foundation::Result<T> trackValue(foundation::Result<T> result, bool reload) {
        if (result.ok()) {
            error.reset();
            if (reload) {
                refresh();
            }
        } else {
            error = result.error().message;
        }
        return result;
    }
};

LibraryModel::LibraryModel(application::AppFacade& facade) : impl_(std::make_unique<Impl>(facade)) {
    impl_->refresh();
}

LibraryModel::~LibraryModel() = default;

void LibraryModel::refresh() {
    impl_->error.reset();
    impl_->refresh();
}

const std::vector<LibraryModel::Item>& LibraryModel::items() const { return impl_->items; }

std::optional<std::string> LibraryModel::lastError() const { return impl_->error; }

foundation::Result<void> LibraryModel::open(std::size_t index, application::Mode target) {
    if (index >= impl_->items.size()) {
        return impl_->track(noSuchItem());
    }
    return impl_->track(impl_->facade.openProject(impl_->items[index].id, target));
}

foundation::Result<void> LibraryModel::create(std::string name) {
    auto created = impl_->facade.createProject(std::move(name));
    if (!created.ok()) {
        return impl_->track(created.error());
    }
    impl_->error.reset();
    impl_->refresh();
    return {};
}

foundation::Result<void> LibraryModel::remove(std::size_t index) {
    if (index >= impl_->items.size()) {
        return impl_->track(noSuchItem());
    }
    auto removed = impl_->track(impl_->facade.deleteProject(impl_->items[index].id));
    if (removed.ok()) {
        impl_->refresh();
    }
    return removed;
}

// --- R2-07 ---

const std::vector<LibraryModel::TemplateChoice>& LibraryModel::templateChoices() {
    static const std::vector<TemplateChoice> choices{
        {"Blank project", "Untitled", application::ProjectTemplate::blank},
        {"MIDI Mixer", "MIDI Mixer", application::ProjectTemplate::midiMixer}};
    return choices;
}

foundation::Result<model::ProjectId> LibraryModel::createFromTemplate(std::size_t choice) {
    if (choice >= templateChoices().size()) {
        return impl_->trackValue<model::ProjectId>(noSuchItem(), false);
    }
    const auto& picked = templateChoices()[choice];
    std::set<std::string> names;
    for (const auto& item : impl_->items) {
        names.insert(item.name);
    }
    std::string name = picked.baseName;
    for (int n = 2; names.contains(name); ++n) {
        name = picked.baseName + " " + std::to_string(n);
    }
    return impl_->trackValue(impl_->facade.createProject(std::move(name), picked.content), true);
}

foundation::Result<model::ProjectId> LibraryModel::createUntitled() {
    return createFromTemplate(0);
}

foundation::Result<void> LibraryModel::rename(std::size_t index, std::string_view name) {
    if (index >= impl_->items.size()) {
        return impl_->track(noSuchItem());
    }
    auto text = trimmed(name);
    if (const auto n = characters(text); n < 1 || n > 100) {
        return impl_->track(foundation::Error{foundation::ErrorCategory::validation,
                                              "presentation.library.name_invalid",
                                              "Name must have 1\xE2\x80\x93"
                                              "100 characters",
                                              "",
                                              {}});
    }
    auto renamed = impl_->track(impl_->facade.renameProject(impl_->items[index].id, text));
    if (renamed.ok()) {
        impl_->refresh();
    }
    return renamed;
}

foundation::Result<model::ProjectId> LibraryModel::duplicate(std::size_t index) {
    if (index >= impl_->items.size()) {
        return impl_->trackValue<model::ProjectId>(noSuchItem(), false);
    }
    return impl_->trackValue(impl_->facade.duplicateProject(impl_->items[index].id), true);
}

foundation::Result<application::ImportResult>
LibraryModel::importBytes(std::string_view bytes, application::ImportMode mode) {
    return impl_->trackValue(impl_->facade.importProject(bytes, mode), true);
}

foundation::Result<std::string> LibraryModel::exportBytes(std::size_t index) {
    if (index >= impl_->items.size()) {
        return impl_->trackValue<std::string>(noSuchItem(), false);
    }
    return impl_->trackValue(impl_->facade.exportProject(impl_->items[index].id), false);
}

std::string LibraryModel::exportFileName(std::size_t index) const {
    if (index >= impl_->items.size()) {
        return {};
    }
    auto name = impl_->items[index].name;
    std::replace_if(
        name.begin(), name.end(),
        [](char c) { return std::string_view{"/\\:*?\"<>|"}.find(c) != std::string_view::npos; },
        '-');
    return name + ".midisurface";
}

std::optional<std::size_t> LibraryModel::indexOf(const model::ProjectId& id) const {
    const auto it = std::find_if(impl_->items.begin(), impl_->items.end(),
                                 [&](const Item& item) { return item.id == id; });
    if (it == impl_->items.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(it - impl_->items.begin());
}

std::vector<std::string> LibraryModel::issueLines(const foundation::Error& error) {
    std::vector<std::string> lines;
    lines.reserve(error.issues.size());
    for (const auto& issue : error.issues) {
        lines.push_back((issue.path.empty() ? "(file)" : issue.path) + ": " + issue.message);
    }
    if (lines.empty()) {
        lines.push_back((error.path.empty() ? "(file)" : error.path) + ": " + error.message);
    }
    return lines;
}

}  // namespace ms::presentation
