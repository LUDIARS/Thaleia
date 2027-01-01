// Domain: ux-surface
#include "screens/charts.h"

#include "screens/page.h"
#include "support/number.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>

namespace thaleia::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;

constexpr double kFull = 100;

std::string tenth(double value) { return support::fixed_text(value, 1); }

struct Point {
    double x;
    double y;
};
std::string pair_text(const Point& point) { return tenth(point.x) + "," + tenth(point.y); }

double share(const Json& value) { return std::clamp(shown_number(value), 0.0, kFull) / kFull; }

constexpr double kRadarSize = 260;

// count 本の軸の index 番目を、上から右回りに置く
Point radar_point(std::size_t index, std::size_t count, double distance) {
    const double angle =
        (-std::numbers::pi / 2) +
        (2 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(count));
    return {.x = (kRadarSize / 2) + (distance * std::cos(angle)),
            .y = (kRadarSize / 2) + (distance * std::sin(angle))};
}

template <class Distance>
std::string radar_polygon(std::size_t count, Distance distance) {
    std::string points;
    for (std::size_t i = 0; i < count; ++i)
        points += (i == 0 ? "" : " ") + pair_text(radar_point(i, count, distance(i)));
    return points;
}

} // namespace

Html sparkline(const Json& history) {
    constexpr double kWidth = 200;
    constexpr double kHeight = 40;
    constexpr double kPad = 4;
    const Json::Array& runs = history.items();
    if (runs.size() < 2) return {};
    std::string points;
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const double along = static_cast<double>(i) / static_cast<double>(runs.size() - 1);
        const Point point{
            .x = kPad + ((kWidth - (kPad * 2)) * along),
            .y = kHeight - kPad -
                 ((kHeight - (kPad * 2)) * shown_number(runs[i].at("total")) / kFull)};
        points += (i == 0 ? "" : " ") + pair_text(point);
    }
    return html(R"(<svg class="spark" width="200" height="40" viewbox="0 0 200 40"><polyline )"
                R"(fill="none" stroke="#2a6df4" stroke-width="2" points="{}"></polyline></svg>)",
                points);
}

Html radar(const Json& axes) {
    constexpr double kRadius = 95;
    constexpr double kLabelDistance = 118 * kRadius / kFull; // 目盛りで 118 の所
    constexpr int kRings = 4;
    const Json::Array& list = axes.items();
    if (list.empty()) return {};
    Html rings;
    for (int ring = 1; ring <= kRings; ++ring) {
        const double distance = kRadius * ring / kRings;
        rings += html(R"(<polygon points="{}" fill="none" stroke="#e3e5ea"></polygon>)",
                      radar_polygon(list.size(), [&](std::size_t) { return distance; }));
    }
    const std::string scores = radar_polygon(
        list.size(), [&](std::size_t i) { return kRadius * share(list[i].at("score")); });
    Html labels;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Point at = radar_point(i, list.size(), kLabelDistance);
        labels += html(R"(<text x="{}" y="{}" text-anchor="middle">{}</text>)", tenth(at.x),
                       tenth(at.y), axis_label(list[i].at("axis")));
    }
    return html(
        R"(<svg width="260" height="260" viewbox="0 0 260 260">{}<polygon points="{}" )"
        R"(fill="#2a6df4" fill-opacity=".22" stroke="#2a6df4" stroke-width="2"></polygon>{}</svg>)",
        rings, scores, labels);
}

Html quadrant_chart(const Json& personas) {
    constexpr double kSize = 360;
    constexpr double kPad = 34;
    constexpr double kInner = kSize - (kPad * 2);
    constexpr double kLeastRadius = 6;
    constexpr double kMoreRadius = 10;
    const auto along = [](const Json& value) { // -1〜+1 を 0〜1 に
        return (std::clamp(shown_number(value), -1.0, 1.0) + 1) / 2;
    };
    Html dots;
    for (std::size_t i = 0; i < personas.items().size(); ++i) {
        const Json& persona = personas.items()[i];
        const double radius = kLeastRadius + (kMoreRadius * share(persona.at("internal")));
        dots += html(
            R"(<circle class="dot" data-persona="{}" cx="{}" cy="{}" r="{}" fill="{}" )"
            R"(fill-opacity=".65" stroke="#fff"><title>{} / 内部 {} / 閾値 {}</title></circle>)",
            i, tenth(kPad + (kInner * along(persona.at("feasibility")))),
            tenth(kPad + (kInner * (1 - along(persona.at("experienceValue"))))), tenth(radius),
            persona.at("pass").as_bool() ? "#1f8a4c" : "#c0392b",
            shown_text(persona.at("displayName")), shown_tenth(persona.at("internal")),
            shown_tenth(persona.at("threshold")));
    }
    return html(R"(<svg id="quadrant" width="360" height="360" viewbox="0 0 360 360">)"
                R"(<line class="axis-line" x1="34" y1="180" x2="326" y2="180"></line>)"
                R"(<line class="axis-line" x1="180" y1="34" x2="180" y2="326"></line>)"
                R"(<text x="326" y="172" text-anchor="end">実現性 高</text>)"
                R"(<text x="34" y="172">実現性 低</text>)"
                R"(<text x="186" y="24">体験価値 高</text>)"
                R"(<text x="186" y="342">体験価値 低</text>)"
                R"(<text class="quadrant-name" x="190" y="48">I 推進</text>)"
                R"(<text class="quadrant-name" x="38" y="48">II 条件付き</text>)"
                R"(<text class="quadrant-name" x="190" y="322">III 再考</text>)"
                R"(<text class="quadrant-name" x="38" y="322">IV 却下</text>{}</svg>)",
                dots);
}

} // namespace thaleia::screens
