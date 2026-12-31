// Domain: ux-surface
#include "screens/page.h"

#include "support/json_shape.h"
#include "support/number.h"

#include <array>
#include <cmath>
#include <utility>

namespace thaleia::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;
using portus::markup::Link;

template <std::size_t Count>
std::string renamed(const std::array<std::pair<std::string_view, const char*>, Count>& names,
                    const Json& value) {
    for (const auto& [name, label] : names)
        if (value.as_string() == name) return label;
    return shown_text(value);
}

} // namespace

Html page(const FrameView& frame, const Html& main) {
    const Html script =
        frame.has_script ? html(R"(<script type="module" src="/assets/app.js"></script>)") : Html();
    const Html lead =
        frame.lead.empty() ? Html() : html(R"(<div class="sub">{}</div>)", frame.lead);
    return html(R"(<!doctype html><html lang="ja"><head><meta charset="utf-8">)"
                R"(<meta name="viewport" content="width=device-width,initial-scale=1">)"
                R"(<title>{}</title><link rel="stylesheet" href="{}">{}</head>)"
                R"(<body><header><h1>{}</h1>{}</header><main>{}</main></body></html>)",
                frame.title, Link(std::string(frame.style)), script, frame.heading, lead, main);
}

Html initiative_page(const Html& main) {
    constexpr std::string_view kTitle = "Thaleia — 施策設計 (成否リスクのスコア化)";
    return page({.title = kTitle,
                 .heading = kTitle,
                 .lead = "企画を入れると UX / 実装コスト / AI 実装可否 / ドメイン解析 / Di 議論 の "
                         "5 軸でスコアと根拠が出ます。",
                 .style = "/assets/style.css",
                 .has_script = true},
                main);
}

std::string shown_text(const Json& value) { return support::text_or(value); }

double shown_number(const Json& value) {
    const double number = support::number_or_zero(value);
    return std::isfinite(number) ? number : 0;
}

std::string shown_tenth(double value) {
    return support::number_text(support::round_to_tenth(value));
}

std::string shown_tenth(const Json& value) { return shown_tenth(shown_number(value)); }

std::string shown_percent(const Json& value) {
    constexpr double kFull = 100;
    return support::rounded_text(shown_number(value) * kFull) + "%";
}

std::string axis_label(const Json& axis) {
    static constexpr std::array<std::pair<std::string_view, const char*>, 5> kLabels{
        {{"ux", "UX"},
         {"cost", "実装コスト"},
         {"ai-feasibility", "AI 実装可否"},
         {"domain", "ドメイン解析"},
         {"discussion", "Di 議論"}}};
    return renamed(kLabels, axis);
}

Html verdict_tag(const Json& verdict) {
    static constexpr std::array<std::pair<std::string_view, const char*>, 3> kLabels{
        {{"go", "go (推進)"},
         {"conditional", "conditional (条件付き)"},
         {"defer", "defer (見送り)"}}};
    return html(R"(<span class="verdict {}">{}</span>)", shown_text(verdict),
                renamed(kLabels, verdict));
}

} // namespace thaleia::screens
