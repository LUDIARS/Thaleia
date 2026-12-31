// Domain: external-clients
#include "clients/ludus.h"

#include <lapilli/fs.hpp>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include <exception>
#include <utility>

namespace thaleia::clients {
namespace {

constexpr const char* kUnavailable = "LudusUnavailableError";

std::string quoted_text(std::string_view value) {
    if (value.size() < 2) return {};
    const char quote = value.front();
    if ((quote != '"' && quote != '\'') || value.back() != quote) return {};
    const std::string_view inner = value.substr(1, value.size() - 2);
    return inner.contains(quote) ? std::string() : std::string(inner);
}

std::vector<std::string> quoted_list(std::string_view value) {
    std::vector<std::string> list;
    if (value.size() < 2 || value.front() != '[' || value.back() != ']') return list;
    for (const std::string& part : portus::split(value.substr(1, value.size() - 2), ',')) {
        std::string text = quoted_text(portus::ecma_trim(part));
        if (!text.empty()) list.push_back(std::move(text));
    }
    return list;
}

std::string file_stem(std::string_view relative) {
    relative.remove_suffix(relative.ends_with(".toml") ? 5 : 0);
    const std::size_t slash = relative.rfind('/');
    return std::string(slash == std::string_view::npos ? relative : relative.substr(slash + 1));
}

} // namespace

LudusPattern parse_lexicon_entry(std::string_view text, std::string_view relative) {
    LudusPattern entry;
    std::string english;
    for (const std::string& raw : portus::split(text, '\n')) {
        const std::string_view line = portus::ecma_trim(raw);
        if (line.starts_with('[')) break;
        const std::size_t equals = line.find('=');
        if (line.empty() || line.starts_with('#') || equals == std::string_view::npos) continue;
        const std::string_view key = portus::ecma_trim(line.substr(0, equals));
        const std::string_view value = portus::ecma_trim(line.substr(equals + 1));
        if (key == "id") entry.id = quoted_text(value);
        if (key == "name_ja") entry.name = quoted_text(value);
        if (key == "name_en") english = quoted_text(value);
        if (key == "summary") entry.summary = quoted_text(value);
        if (key == "tags") entry.tags = quoted_list(value);
        if (key == "genres") entry.genres = quoted_list(value);
    }
    if (entry.id.empty()) entry.id = file_stem(relative);
    if (entry.name.empty()) entry.name = english.empty() ? entry.id : std::move(english);
    entry.category = std::string(relative.substr(0, relative.find('/')));
    return entry;
}

support::Expected<LudusLexicon> load_lexicon(const std::filesystem::path& repo_dir) {
    constexpr std::size_t kMaxFileBytes = std::size_t{4} * 1024 * 1024;
    const std::filesystem::path folder = repo_dir / "spec" / "data" / "game-lexicon";
    std::vector<std::string> files;
    try {
        files = lapilli::fs::list_files_recursive(folder);
    } catch (const std::exception&) { // 開けない、または項目が多すぎる
        return support::failure(kUnavailable);
    }
    std::erase_if(files, [](const std::string& file) { return !file.ends_with(".toml"); });
    if (files.empty()) return support::failure(kUnavailable);
    LudusLexicon lexicon;
    for (const std::string& relative : files) {
        const lapilli::fs::ReadResult read =
            lapilli::fs::read_file(folder / lapilli::fs::from_utf8(relative), kMaxFileBytes);
        if (read.status != lapilli::fs::ReadStatus::ok) {
            ++lexicon.unreadable;
            continue;
        }
        lexicon.patterns.push_back(
            parse_lexicon_entry(portus::utf8_decode_lossy(read.bytes, false), relative));
    }
    return lexicon;
}

} // namespace thaleia::clients
