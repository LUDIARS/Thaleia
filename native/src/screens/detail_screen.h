// Domain: ux-surface
#pragma once
// 施策 1 件の画面。最新の評価の点、理由、議論の四象限、危険度、凡庸さ、根拠を出す
#include "runtime/config.h"

#include <portus/json.hpp>
#include <portus/markup.hpp>

namespace thaleia::screens {

struct DetailView {
    const portus::Json& initiative;
    const portus::Json& evaluation; // まだ無ければ null
    const portus::Json& diff;       // 前回との差 (evaluation_diff)
};
[[nodiscard]] portus::markup::Html detail_screen(const runtime::Config& config,
                                                 const DetailView& view);

[[nodiscard]] portus::markup::Html missing_screen();

} // namespace thaleia::screens
