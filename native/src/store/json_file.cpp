// Domain: persistence
#include "store/json_file.h"

#include <lapilli/fs.hpp>

#include <portus/text.hpp>
#include <portus/web/text/pretty_json.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <system_error>

namespace thaleia::store {
namespace {

using portus::Json;

constexpr std::size_t kMaxBytes = std::size_t{256} * 1024 * 1024;
constexpr std::size_t kMaxDepth = 512;
constexpr const char* kFileFailure = "Error"; // Node 版が投げる fs の失敗の名前

} // namespace

support::Expected<Json> read_json(const std::filesystem::path& file) {
    const lapilli::fs::ReadResult read = lapilli::fs::read_file(file, kMaxBytes);
    if (read.status == lapilli::fs::ReadStatus::missing) return Json();
    if (read.status != lapilli::fs::ReadStatus::ok) return support::failure(kFileFailure);
    try {
        return Json::parse(portus::utf8_decode_lossy(read.bytes, false), kMaxDepth);
    } catch (const portus::JsonError&) {
        return support::failure("SyntaxError");
    }
}

support::Expected<bool> write_json(const std::filesystem::path& file, const Json& value) {
    try {
        lapilli::fs::write_file_atomic(file, portus::web::js::pretty_json(value));
        return true;
    } catch (const lapilli::fs::FsError&) {
        return support::failure(kFileFailure);
    }
}

support::Expected<std::vector<std::filesystem::path>> list_json_files(
    const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (std::filesystem::directory_iterator entry(folder, error), end; !error && entry != end;
         entry.increment(error)) {
        if (entry->path().extension() == ".json") files.push_back(entry->path());
    }
    if (error == std::errc::no_such_file_or_directory) return files;
    if (error) return support::failure(kFileFailure);
    std::ranges::sort(files, std::greater{});
    return files;
}

std::string stamp_for_file(std::string_view iso_time) {
    std::string name(iso_time);
    std::ranges::replace_if(name, [](char c) { return c == ':' || c == '.'; }, '-');
    return name;
}

} // namespace thaleia::store
