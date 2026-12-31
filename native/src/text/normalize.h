// Domain: evaluation
#pragma once
// 名寄せと語の切り出し
//   1. LLM が挙げたドメインの候補を、Anatomia の検出ドメイン名へ寄せる
//   2. 企画の本文を語に割り、既存パターンとの重なりを測る (凡庸性)
#include <string>
#include <string_view>
#include <unordered_set>

namespace thaleia::text {

// NFKC + 小文字 + 空白と記号 (_ - . /) を除く。"Player Move" と "player-move" が同じになる
[[nodiscard]] std::string normalize_name(std::string_view name);

using TokenSet = std::unordered_set<std::string>;

// 英数字の語と、2 文字以上続く漢字・カタカナ。形態素解析は持たない。ひらがなだけの塊は採らない
[[nodiscard]] TokenSet token_set(std::string_view text);

// 重なった数 / 小さい方の大きさ。短いパターンと長い本文を比べるので、Jaccard は使わない
[[nodiscard]] double overlap_coefficient(const TokenSet& a, const TokenSet& b);

} // namespace thaleia::text
