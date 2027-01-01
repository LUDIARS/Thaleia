// Domain: ux-surface
#pragma once
// 点の推移、5 軸のレーダー、ペルソナの四象限の図 (SVG)
#include <portus/json.hpp>
#include <portus/markup.hpp>

namespace thaleia::screens {

// 総合点の折れ線。2 回以上の評価があるときだけ
[[nodiscard]] portus::markup::Html sparkline(const portus::Json& history);
// 外側の線が 100 点
[[nodiscard]] portus::markup::Html radar(const portus::Json& axes);
// 点がペルソナで、大きさが内部スコア、色が合否
[[nodiscard]] portus::markup::Html quadrant_chart(const portus::Json& personas);

} // namespace thaleia::screens
