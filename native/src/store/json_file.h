// Domain: persistence
#pragma once
// data/ の JSON ファイル。DB は持たず、これが正本になる
#include "support/expected.h"

#include <portus/json.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace thaleia::store {

// 無ければ null。壊れている、読めないときは失敗 (黙って無いことにしない)
[[nodiscard]] support::Expected<portus::Json> read_json(const std::filesystem::path& file);
// 書き終えてから入れ替えるので、途中のものは見えない。失敗すれば前の中身が残る
[[nodiscard]] support::Expected<bool> write_json(const std::filesystem::path& file,
                                                 const portus::Json& value);
// フォルダの中の .json を、名前の新しい順に。フォルダが無ければ空
[[nodiscard]] support::Expected<std::vector<std::filesystem::path>> list_json_files(
    const std::filesystem::path& folder);

// ISO の時刻を、Windows でも使えるファイル名にする。名前の順 = 時刻の順
[[nodiscard]] std::string stamp_for_file(std::string_view iso_time);

} // namespace thaleia::store
