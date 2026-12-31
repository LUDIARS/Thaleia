// Domain: traceability-links
#pragma once
// 根拠から、上流の画面の該当する場所を開くアドレス
#include <portus/json.hpp>

#include <optional>
#include <string>

namespace thaleia::links {

// 画面のアドレスが未設定か、http(s) でないとき、利用者名や合言葉を含むときは null (リンクにしない)
[[nodiscard]] portus::Json discutere_gap_url(const std::optional<std::string>& web_url,
                                             const std::string& gap_id);
[[nodiscard]] portus::Json genius_card_url(const std::optional<std::string>& web_url,
                                           const std::string& card_id);

} // namespace thaleia::links
