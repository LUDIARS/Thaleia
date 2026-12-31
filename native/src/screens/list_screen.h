// Domain: ux-surface
#pragma once
// 最初の画面。施策の一覧と、新しい施策の登録
#include "runtime/config.h"

#include <portus/json.hpp>
#include <portus/markup.hpp>

namespace thaleia::screens {

// summaries は InitiativeStore::summaries の並び
[[nodiscard]] portus::markup::Html list_screen(const runtime::Config& config,
                                               const portus::Json::Array& summaries);

// 未設定の上流のお知らせ。全部そろっていれば空
[[nodiscard]] portus::markup::Html upstream_notice(const runtime::Config& config);

} // namespace thaleia::screens
