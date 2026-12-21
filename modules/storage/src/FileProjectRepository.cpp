#include "ms/storage/FileProjectRepository.h"

#include "ms/storage/CodecStages.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace ms::storage {

namespace {

namespace fs = std::filesystem;

foundation::Error ioError(std::string code, std::string message, const fs::path& path) {
    return foundation::Error{
        foundation::ErrorCategory::io, std::move(code), std::move(message), path.string(), {}};
}

// The id becomes a file name: only the id pattern of DATA_MODEL.md §1 is allowed (no separators).
bool safeId(const std::string& id) {
    return !id.empty() && id.size() <= 64 && std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '-';
    });
}

foundation::Error badId(const std::string& id) {
    return foundation::Error{foundation::ErrorCategory::validation,
                             "storage.invalid_id",
                             "project id '" + id + "' cannot be a file name",
                             "/id",
                             {}};
}

std::optional<std::string> readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string nowIso() {
    const auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
    gmtime_r(&t, &tm);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

}  // namespace

FileProjectRepository::FileProjectRepository(std::filesystem::path directory,
                                             const registry::ControlTypeRegistry& types)
    : directory_(std::move(directory)), types_(types) {}

foundation::Result<std::vector<ProjectSummary>> FileProjectRepository::list() {
    std::error_code ec;
    std::vector<ProjectSummary> out;
    std::vector<std::pair<fs::path, fs::path>> adopt;  // renamed after the iteration
    for (fs::directory_iterator it(directory_, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != ".midisurface")
            continue;
        const auto text = readFile(it->path());
        if (!text)
            continue;
        // ponytail: structural decode only, a listing need not run the full validation
        auto project = decodeStructural(*text);
        if (!project.ok())
            continue;
        const auto& p = project.value();
        if (it->path().stem() != p.id.value()) {
            // A file copied in by hand under another name: load and save use <id>.midisurface
            // (DATA_MODEL.md §1), so it is adopted under that name; one already there wins.
            const auto target = directory_ / (p.id.value() + ".midisurface");
            std::error_code probe;
            if (!safeId(p.id.value()) || fs::exists(target, probe))
                continue;
            adopt.emplace_back(it->path(), target);
        }
        out.push_back({p.id, p.meta.name, p.meta.modifiedAt});
    }
    if (ec)
        return ioError("storage.io.list_failed", "cannot list the projects directory", directory_);
    for (const auto& [from, to] : adopt) {
        std::error_code ignore;  // ponytail: a failed rename only makes that item fail to open
        fs::rename(from, to, ignore);
    }
    std::sort(out.begin(), out.end(), [](const ProjectSummary& a, const ProjectSummary& b) {
        return a.name != b.name ? a.name < b.name : a.id < b.id;
    });
    return out;
}

foundation::Result<LoadedProject> FileProjectRepository::load(model::ProjectId id) {
    if (!safeId(id.value()))
        return badId(id.value());
    const auto path = directory_ / (id.value() + ".midisurface");
    const auto text = readFile(path);
    if (!text)
        return ioError("storage.io.read_failed", "cannot read the project file", path);
    return ProjectCodec::decode(*text, types_);
}

foundation::Result<void> FileProjectRepository::save(const model::Project& project) {
    if (!safeId(project.id.value()))
        return badId(project.id.value());
    model::Project stamped = project;  // REQ-DATA: modifiedAt is set on every save
    stamped.meta.modifiedAt = nowIso();
    if (!stamped.meta.createdAt)
        stamped.meta.createdAt = *stamped.meta.modifiedAt;

    const auto target = directory_ / (project.id.value() + ".midisurface");
    const auto temp = directory_ / (project.id.value() + ".midisurface.tmp");
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        const auto text = ProjectCodec::encode(stamped, types_);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.flush();
        if (!out) {
            std::error_code ignore;
            fs::remove(temp, ignore);
            return ioError("storage.io.write_failed", "cannot write the project file", temp);
        }
    }
    std::error_code ec;
    fs::rename(temp, target, ec);
    if (ec) {
        std::error_code ignore;
        fs::remove(temp, ignore);
        return ioError("storage.io.rename_failed", "cannot replace the project file", target);
    }
    return {};
}

foundation::Result<void> FileProjectRepository::remove(model::ProjectId id) {
    if (!safeId(id.value()))
        return badId(id.value());
    const auto path = directory_ / (id.value() + ".midisurface");
    std::error_code ec;
    if (!fs::remove(path, ec) || ec) {
        return ioError("storage.io.remove_failed", "cannot remove the project file", path);
    }
    return {};
}

}  // namespace ms::storage
