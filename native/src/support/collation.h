// Domain: native-foundation
#pragma once
// 名前や見出しを並べる順。Node 版の localeCompare (ICU、言語は en) と同じ順になる
//   対象は ASCII とその全角、かな、よく使う記号、漢字 (番号順)。それ以外の文字は番号順に置く。
//   日本語の Windows の Node 版は漢字を JIS の順に並べるので、そこだけは違う
#include <compare>
#include <string_view>

namespace thaleia::support {

// a が前なら less。見分けの付かない組 (同じ文字列など) は equivalent
[[nodiscard]] std::weak_ordering compare_names(std::string_view a, std::string_view b);

} // namespace thaleia::support
