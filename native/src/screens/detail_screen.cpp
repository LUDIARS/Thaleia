// Domain: ux-surface
#include "screens/detail_screen.h"

#include "aggregate/verdict.h"
#include "screens/charts.h"
#include "screens/list_screen.h"
#include "screens/page.h"

#include <portus/web/text/coerce.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace thaleia::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;
using portus::markup::Link;

constexpr std::string_view kBackLink = "← 一覧へ";

bool has_items(const Json& list) { return !list.items().empty(); }

std::string joined(const Json& list, std::string_view separator) {
    std::string line;
    for (const Json& each : list.items()) {
        if (&each != list.items().data()) line += separator;
        line += shown_text(each);
    }
    return line;
}

std::string signed_tenth(const Json& delta) {
    return (shown_number(delta) >= 0 ? "+" : "") + shown_tenth(delta);
}

Html bullet_list(const Json& items, std::string_view when_empty) {
    if (!has_items(items)) return html(R"(<div class="muted">{}</div>)", when_empty);
    Html rows;
    for (const Json& item : items.items()) rows += html("<li>{}</li>", shown_text(item));
    return html("<ul>{}</ul>", rows);
}

Html missing_list(const Json& missing) {
    if (!has_items(missing)) return {};
    Html rows;
    for (const Json& each : missing.items())
        rows +=
            html("<li>{} — {}</li>", shown_text(each.at("code")), shown_text(each.at("reason")));
    return html(R"(<h3>欠損</h3><ul class="missing">{}</ul>)", rows);
}

Html heading_panel(const DetailView& view) {
    const Json& initiative = view.initiative;
    const Json& evaluation = view.evaluation;
    const Json& repo = initiative.at("repoPath");
    const std::string about = shown_text(initiative.at("kind")) + " / project " +
                              shown_text(initiative.at("project")) +
                              (portus::web::js::truthy(repo) ? " / repo " + shown_text(repo) : "");
    Html result;
    if (evaluation.is_null()) {
        result = html(
            R"(<p class="muted">まだ評価されていません。 「評価する」を押すと 5 軸を走らせます。</p>)");
    } else {
        const Json& delta = view.diff.at("totalDelta");
        result = html(
            R"(<div class="row after">{}<b class="score">{}</b><span class="muted">/ 100</span>)"
            R"(<span class="muted">confidence {}</span>{}</div>)",
            verdict_tag(evaluation.at("verdict")), shown_tenth(evaluation.at("total")),
            shown_percent(evaluation.at("confidence")),
            delta.is_null() ? Html()
                            : html(R"(<span class="muted">前回比 {}</span>)", signed_tenth(delta)));
        if (shown_number(evaluation.at("confidence")) < aggregate::kConfidenceHoldThreshold) {
            result +=
                html(R"(<div class="notice warn">confidence が {} 未満です。 上流の欠損が多いため)"
                     R"(判定は保留として扱ってください。</div>)",
                     shown_tenth(aggregate::kConfidenceHoldThreshold));
        }
    }
    return html(R"(<div class="panel"><h2>{}</h2><div class="muted">{}</div>{}</div>)",
                shown_text(initiative.at("title")), about, result);
}

Html axis_table(const Json& axes, const Json& diff) {
    const auto delta_of = [&](const Json& axis) {
        for (const Json& each : diff.at("axisDeltas").items())
            if (each.at("axis") == axis.at("axis") && !each.at("delta").is_null())
                return signed_tenth(each.at("delta"));
        return std::string("-");
    };
    Html rows;
    for (const Json& axis : axes.items()) {
        const std::size_t missing = axis.at("missing").items().size();
        rows += html(
            R"(<tr><td>{}</td><td>{}</td><td>{}</td><td>{}</td><td class="missing">{}</td></tr>)",
            axis_label(axis.at("axis")), shown_tenth(axis.at("score")), delta_of(axis),
            shown_percent(axis.at("confidence")),
            missing == 0 ? "-" : std::to_string(missing) + " 件");
    }
    return html(R"(<table><thead><tr><th>軸</th><th>スコア</th><th>前回比</th><th>confidence</th>)"
                R"(<th>欠損</th></tr></thead><tbody>{}</tbody></table>)",
                rows);
}

Html score_panels(const DetailView& view) {
    const Json& evaluation = view.evaluation;
    const Json& axes = evaluation.at("axes");
    const Html conditions = evaluation.at("verdict").as_string() == "conditional"
                                ? html("<h3>条件 (これを埋めれば go)</h3>{}",
                                       bullet_list(evaluation.at("conditions"), "なし"))
                                : Html();
    return html(R"(<div class="grid2"><div class="panel"><h3>5 軸</h3>{}{}</div>)"
                R"(<div class="panel"><h3>減点理由</h3>{}{}</div></div>)",
                radar(axes), axis_table(axes, view.diff),
                bullet_list(evaluation.at("reasons"), "減点なし"), conditions);
}

Html utterance_item(const Json& utterance) {
    const Json& agree = utterance.at("agree");
    const Json& score = utterance.at("score");
    std::string note = "(未採点)";
    if (!agree.is_null()) note = portus::web::js::truthy(agree) ? "(同意)" : "(不同意)";
    if (!score.is_null()) note += " score " + shown_tenth(score);
    return html(R"(<li>{} <span class="muted">{}</span></li>)", shown_text(utterance.at("content")),
                note);
}

// 点か名前を押したときに開く、ペルソナ 1 人の内訳
Html persona_panel(const Json& persona, std::size_t index) {
    const Json& breakdown = persona.at("breakdown");
    const std::string traits = joined(persona.at("traits"), ", ");
    Html utterances;
    for (const Json& utterance : persona.at("utterances").items())
        utterances += utterance_item(utterance);
    const std::string score = "内部スコア " + shown_tenth(persona.at("internal")) + " = opinion " +
                              shown_percent(breakdown.at("opinion")) + " / consensus " +
                              shown_percent(breakdown.at("consensus")) + " / traitFit " +
                              shown_percent(breakdown.at("traitFit")) + " → 閾値 " +
                              shown_tenth(persona.at("threshold")) + " に対し " +
                              (persona.at("pass").as_bool() ? "pass" : "fail");
    const std::string quadrant = "象限 " + shown_text(persona.at("quadrant")) + " (実現性 " +
                                 shown_tenth(persona.at("feasibility")) + " / 体験価値 " +
                                 shown_tenth(persona.at("experienceValue")) + ")";
    return html(
        R"(<div class="panel persona" id="persona-{}" hidden><b>{}</b><div class="muted">traits: {}</div>)"
        R"(<div class="muted">{}</div><div class="muted">{}</div><h3>発話</h3><ul>{}</ul></div>)",
        index, shown_text(persona.at("displayName")), traits.empty() ? "(なし)" : traits, score,
        quadrant, utterances);
}

Html persona_table(const Json& personas) {
    if (!has_items(personas)) return html(R"(<div class="muted">ペルソナがいません。</div>)");
    Html rows;
    for (std::size_t i = 0; i < personas.items().size(); ++i) {
        const Json& persona = personas.items()[i];
        const char* result = persona.at("pass").as_bool() ? "pass" : "fail";
        rows += html(R"(<tr><td><a href="#personaDetail" data-persona="{}">{}</a></td><td>{}</td>)"
                     R"(<td>{}</td><td>{}</td><td class="{}">{}</td></tr>)",
                     i, shown_text(persona.at("displayName")), shown_text(persona.at("quadrant")),
                     shown_tenth(persona.at("internal")), shown_tenth(persona.at("threshold")),
                     result, result);
    }
    return html(R"(<table class="personas"><thead><tr><th>ペルソナ</th><th>象限</th><th>内部</th>)"
                R"(<th>閾値</th><th>合否</th></tr></thead><tbody>{}</tbody></table>)",
                rows);
}

Html discussion_panel(const Json& discussion) {
    const Json& personas = discussion.at("personas");
    const Json& counts = discussion.at("quadrantCounts");
    std::string summary;
    for (const char* quadrant : {"I", "II", "III", "IV"})
        summary += std::string(summary.empty() ? "" : " / ") + quadrant + " " +
                   shown_tenth(counts.at(quadrant));
    const std::string gap = shown_text(discussion.at("gapId"));
    if (!gap.empty()) summary += " / gapId " + gap;
    Html details;
    for (std::size_t i = 0; i < personas.items().size(); ++i)
        details += persona_panel(personas.items()[i], i);
    return html(
        R"(<div class="panel"><h3>Di 四象限 (点 = ペルソナ / サイズ = 内部スコア / 色 = 単独合否)</h3>)"
        R"(<div class="grid2"><div>{}<div class="muted">{}</div></div><div>)"
        R"(<div id="personaDetail"><div id="personaHint" class="muted">)"
        R"(点をクリックすると内訳と発話が出ます。</div>{}</div>{}</div></div></div>)",
        quadrant_chart(personas), summary, details, persona_table(personas));
}

Html degrade_panel(const Json& degrade) {
    constexpr double kFull = 100;
    const Json& breakdown = degrade.at("breakdown");
    Html parts;
    for (const auto& [label, key] :
         {std::pair("fan-in", "fanIn"), std::pair("hotspot 度", "hotspot"),
          std::pair("回帰テスト充足率", "regressionCoverage"),
          std::pair("二層不整合", "layerMismatch")})
        parts += html("<tr><th>{}</th><td>{}</td></tr>", label, shown_percent(breakdown.at(key)));
    Html repay;
    for (const Json& item : degrade.at("repayFirst").items()) {
        const std::string detail = shown_text(item.at("detail"));
        repay += html("<li>[{}] {}{}</li>", shown_text(item.at("kind")),
                      shown_text(item.at("label")), detail.empty() ? "" : " — " + detail);
    }
    return html(
        R"(<div class="panel"><h3>デグレード危険度 {}% </h3><table><tbody>{}</tbody></table>)"
        R"(<h3>Augur が要求した検査</h3>{}<h3>先に返済</h3>{}{}</div>)",
        shown_tenth(shown_number(degrade.at("risk")) * kFull), parts,
        bullet_list(degrade.at("requiredChecks"), "(取得できていない)"),
        repay.empty() ? html(R"(<div class="muted">なし</div>)") : html("<ul>{}</ul>", repay),
        missing_list(degrade.at("missing")));
}

Html match_table(const Json& banality) {
    if (has_items(banality.at("matches"))) {
        Html rows;
        for (const Json& match : banality.at("matches").items())
            rows +=
                html("<tr><td>{}</td><td>{}</td><td>{}</td></tr>", shown_text(match.at("pattern")),
                     shown_text(match.at("source")), shown_percent(match.at("similarity")));
        return html(
            "<table><thead><tr><th>既存パターン</th><th>出どころ</th><th>類似度</th></tr>"
            "</thead><tbody>{}</tbody></table>",
            rows);
    }
    if (has_items(banality.at("missing")))
        return html(
            R"(<div class="missing">参照データが欠損しているため新規性を判定できません。</div>)");
    return html(R"(<div class="muted">既存パターンに当たりませんでした (新規性が高い)。</div>)");
}

Html banality_panel(const Json& banality) {
    return html(
        R"(<div class="panel"><h3>凡庸性 {} (ペナルティ −{} 点 / 判定方式 {})</h3>{}{}</div>)",
        shown_percent(banality.at("banality")), shown_tenth(banality.at("penalty")),
        shown_text(banality.at("method")), match_table(banality),
        missing_list(banality.at("missing")));
}

Html missing_rows(std::string_view owner, const Json& missing) {
    Html rows;
    for (const Json& each : missing.items())
        rows += html(R"(<tr><td>{}</td><td class="missing">missing</td><td>{}</td>)"
                     R"(<td class="muted">{}</td></tr>)",
                     owner, shown_text(each.at("code")), shown_text(each.at("reason")));
    return rows;
}

Html evidence_panel(const Json& evaluation) {
    Html rows;
    for (const Json& axis : evaluation.at("axes").items()) {
        const std::string owner = axis_label(axis.at("axis"));
        for (const Json& evidence : axis.at("evidence").items()) {
            const std::string label = shown_text(evidence.at("label"));
            const std::string url = shown_text(evidence.at("url"));
            const Html content =
                url.empty() ? html("{}", label)
                            : html(R"(<a href="{}" target="_blank" rel="noreferrer">{}</a>)",
                                   Link(url), label);
            rows += html(R"(<tr><td>{}</td><td>{}</td><td>{}</td><td class="muted">{}</td></tr>)",
                         owner, shown_text(evidence.at("source")), content,
                         shown_text(evidence.at("detail")));
        }
        rows += missing_rows(owner, axis.at("missing"));
    }
    rows += missing_rows("凡庸性ルール", evaluation.at("banality").at("missing"));
    rows += missing_rows("デグレードルール", evaluation.at("degrade").at("missing"));
    return html(
        R"(<div class="panel"><h3>根拠 (evidence / missing)</h3><table><thead><tr><th>軸</th>)"
        R"(<th>出どころ</th><th>内容</th><th>詳細</th></tr></thead><tbody>{}</tbody></table></div>)",
        rows);
}

} // namespace

Html detail_screen(const runtime::Config& config, const DetailView& view) {
    const Json& evaluation = view.evaluation;
    Html detail = heading_panel(view);
    if (!evaluation.is_null()) {
        detail += score_panels(view);
        if (!evaluation.at("discussion").is_null())
            detail += discussion_panel(evaluation.at("discussion"));
        if (!evaluation.at("degrade").is_null()) detail += degrade_panel(evaluation.at("degrade"));
        if (!evaluation.at("banality").is_null())
            detail += banality_panel(evaluation.at("banality"));
        detail += evidence_panel(evaluation);
    }
    return initiative_page(html(
        R"({}<section><div class="row form-row"><a class="button ghost" href="/">{}</a>)"
        R"(<button id="evaluate" type="button" data-url="/api/initiatives/{}/evaluate">評価する</button>)"
        R"(<span id="evalMsg" class="muted" role="status"></span></div><div id="detail">{}</div></section>)",
        upstream_notice(config), kBackLink, shown_text(view.initiative.at("id")), detail));
}

Html missing_screen() {
    return initiative_page(html(R"(<p>この施策は見つかりません。</p>)"
                                R"(<a class="button ghost" href="/">{}</a>)",
                                kBackLink));
}

} // namespace thaleia::screens
