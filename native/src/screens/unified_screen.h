// Domain: ux-surface
#pragma once
// 統合ビューの画面。条件はアドレスに載るので、開き直しても同じ結果になる
#include <portus/json.hpp>
#include <portus/markup.hpp>

#include <string>
#include <string_view>

namespace thaleia::screens {

// 入力欄に残す条件
struct UnifiedQuery {
    std::string anatomia_project;
    std::string praeforma_project;
    std::string label;
};
// 条件がまだ無いとき
[[nodiscard]] portus::markup::Html unified_start(const UnifiedQuery& query);
// view は unified::build_view の JSON
[[nodiscard]] portus::markup::Html unified_result(const UnifiedQuery& query,
                                                  const portus::Json& view);
[[nodiscard]] portus::markup::Html unified_error(const UnifiedQuery& query,
                                                 std::string_view message);

} // namespace thaleia::screens
