// Domain: evaluation
#include "aggregate/verdict.h"
#include "evaluators/ai_feasibility.h"
#include "evaluators/axis.h"
#include "evaluators/cost.h"
#include "evaluators/degrade_risk.h"
#include "evaluators/domain.h"
#include "evaluators/project_facts.h"
#include "evaluators/targets.h"
#include "evaluators/ux.h"
#include "rules/banality.h"
#include "rules/defer.h"

#include <lapilli/test/check.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace thaleia;
using namespace thaleia::evaluators;

bool is_near(double a, double b) { return std::abs(a - b) < 1e-3; }

bool has_code(const initiative::MissingList& missing, std::string_view code) {
    return std::ranges::any_of(missing, [&](const auto& each) { return each.code == code; });
}

bool mentions(const initiative::EvidenceList& evidence, std::string_view text) {
    return std::ranges::any_of(
        evidence, [&](const auto& each) { return each.label.find(text) != std::string::npos; });
}

std::vector<initiative::AxisResult> axes_of(double score, double confidence = 1) {
    std::vector<initiative::AxisResult> axes;
    for (const initiative::Axis axis : initiative::kAxes)
        axes.push_back({.axis = axis,
                        .score = score,
                        .confidence = confidence,
                        .evidence = {},
                        .missing = {}});
    return axes;
}

} // namespace

LAPILLI_TEST("点と確からしさは範囲に収め、数でなければ 0 にする") {
    LAPILLI_CHECK_EQ(clamp_score(100.4), 100.0);
    LAPILLI_CHECK_EQ(clamp_score(49.96), 50.0);
    LAPILLI_CHECK_EQ(clamp_score(std::numeric_limits<double>::infinity()), 0.0);
    LAPILLI_CHECK_EQ(clamp_unit(-1), 0.0);
    LAPILLI_CHECK_EQ(confidence_from_coverage(4, 1), 0.75);
    LAPILLI_CHECK_EQ(confidence_from_coverage(2, 5), 0.05);
}

LAPILLI_TEST("UX: 重みを付けて平均し、範囲の外の採点は丸める") {
    LAPILLI_CHECK(is_near(weighted_rubric({80, 60, 70, 90}), 76));
    LAPILLI_CHECK(is_near(weighted_rubric({500, -20, 100, 100}), 80));
}

LAPILLI_TEST("UX: 食い違い 1 件で 8 点引き、採点が取れなければ中立の点にする") {
    const auto scored = [](std::vector<ExperienceConflict> conflicts) {
        return score_ux({.scores = UxRubric{80, 60, 70, 90},
                         .intended_affect = "一撃で気持ちよく倒す",
                         .known_surfaces = 3,
                         .conflicts = std::move(conflicts),
                         .missing = {}});
    };
    const auto base = scored({});
    const auto conflicted = scored({{.constraint = "応答 20 ms", .detail = "毎フレーム呼ぶ"}});
    LAPILLI_CHECK_EQ(base.confidence, 1.0);
    LAPILLI_CHECK_EQ(conflicted.score, base.score - 8);
    LAPILLI_CHECK(mentions(conflicted.evidence, "体験制約と矛盾"));

    const auto unknown =
        score_ux({.scores = std::nullopt,
                  .intended_affect = std::nullopt,
                  .conflicts = {},
                  .missing = {{.code = "a", .reason = ""}, {.code = "b", .reason = ""}}});
    LAPILLI_CHECK_EQ(unknown.score, 50.0);
    LAPILLI_CHECK(is_near(unknown.confidence, 1.0 / 3));
}

LAPILLI_TEST("コスト: 面積が小さいほど高い。新しいドメインは中央値の 1.5 倍で見積もる") {
    const DomainSurface small{.domain = "links", .files = 3, .functions = 10, .fan_in = 2};
    const DomainSurface large{.domain = "core", .files = 40, .functions = 300, .fan_in = 120};
    LAPILLI_CHECK_EQ(surface_size(small), 18.0);
    const std::vector mixed{small, DomainSurface{.domain = "new", .is_new = true}};
    LAPILLI_CHECK_EQ(summarize_surface(mixed, 100).total(), 168.0);
    LAPILLI_CHECK_EQ(summarize_surface(mixed, 0).from_new, 1.5);
    LAPILLI_CHECK_EQ(surface_to_score(0), 100.0);
    LAPILLI_CHECK_EQ(surface_to_score(10'000), 0.0);
    LAPILLI_CHECK(score_cost(std::vector{small}, 40, {}).score >
                  score_cost(std::vector{large}, 40, {}).score);
    const auto nowhere = score_cost({}, 40, {});
    LAPILLI_CHECK_EQ(nowhere.score, 50.0);
    LAPILLI_CHECK(has_code(nowhere.missing, "cost_no_target_domain"));
}

LAPILLI_TEST("AI 実装可否: 足場は取れた方だけで、過去の判断は見送りの割合で決まる") {
    LAPILLI_CHECK(is_near(scaffolding_signal(0.4, 0.6), 0.5));
    LAPILLI_CHECK_EQ(scaffolding_signal(0.4, std::nullopt), 0.4);
    LAPILLI_CHECK_EQ(scaffolding_signal(std::nullopt, std::nullopt), 0.5);
    const PriorJudgment positive{.situation = "似た施策", .judgment = "進めた", .url = {}};
    const PriorJudgment negative{.situation = "似た施策",
                                 .judgment = "見送り",
                                 .is_negative = true,
                                 .url = "http://ge/?card=c"};
    LAPILLI_CHECK_EQ(priors_signal({}), 0.5);
    LAPILLI_CHECK_EQ(priors_signal(std::vector{positive, negative}), 0.5);
    LAPILLI_CHECK_EQ(priors_signal(std::vector{negative, negative}), 0.0);

    FeasibilityInput input{.specificity = Specificity{1, 1, 1},
                           .spec_link_density = 0.8,
                           .test_quota_fill = 0.8,
                           .priors = {positive},
                           .split_plan = {"配線してからテストを足す"},
                           .missing = {}};
    const auto without = score_ai_feasibility(input);
    LAPILLI_CHECK(mentions(without.evidence, "分割案"));
    input.priors.push_back(negative);
    input.missing.push_back({.code = "genius_query_unavailable", .reason = ""});
    const auto with_negative = score_ai_feasibility(input);
    LAPILLI_CHECK(with_negative.score < without.score);
    LAPILLI_CHECK_EQ(with_negative.confidence, 0.75);
    LAPILLI_CHECK(mentions(with_negative.evidence, "過去に見送った判断"));
}

LAPILLI_TEST("ドメイン: 二層の食い違いと、終わっていない整理を引く") {
    const LayerStatus aligned{.domain = "evaluation",
                              .in_business = true,
                              .in_program = true,
                              .is_linked = true,
                              .open_proposals = {}};
    LAPILLI_CHECK_EQ(score_domain(std::vector{aligned}, {}).score, 100.0);
    LayerStatus unlinked = aligned;
    unlinked.is_linked = false;
    LAPILLI_CHECK_EQ(score_domain(std::vector{unlinked}, {}).score, 85.0);
    LAPILLI_CHECK_EQ(summarize_consistency(std::vector{aligned, unlinked}).mismatch_ratio, 0.5);
    LAPILLI_CHECK_EQ(summarize_consistency({}).mismatch_ratio, 0.0);
    LayerStatus owing = aligned;
    owing.open_proposals.assign(5, {.rule = "god-module", .action = "split"});
    const auto indebted = score_domain(std::vector{owing}, {});
    LAPILLI_CHECK_EQ(indebted.score, 85.0); // 1 つのドメインで 15 点まで
    LAPILLI_CHECK(mentions(indebted.evidence, "先に返済"));
    const auto nowhere = score_domain({}, {});
    LAPILLI_CHECK_EQ(nowhere.score, 50.0);
    LAPILLI_CHECK(has_code(nowhere.missing, "domain_no_target_domain"));
}

LAPILLI_TEST("別のドメインへのつながりは、その組がそろっている証拠にしない") {
    ProjectFacts facts;
    facts.domains = {"A"};
    facts.implementors.set("A", {"symbol-a"});
    facts.business_domains = {{.id = "business-a", .name = "A", .program_domains = {"B"}}};
    facts.program_view.domains = {{.id = "A", .business_domains = {}},
                                  {.id = "B", .business_domains = {"business-a"}}};
    const std::vector<DomainTarget> targets{{.raw = "a", .matched = "A"}};
    const LayerStatus status = layer_statuses(facts, targets).front();
    LAPILLI_CHECK(status.in_business && status.in_program && !status.is_linked);
}

LAPILLI_TEST("入口からの到達が空なら、全体のつながりで数える") {
    ProjectFacts facts;
    facts.implementors.set("evaluation", {"inside"});
    facts.graph = clients::Graph{.nodes = {}, .edges = {{.from = "outside", .to = "inside"}}};
    LAPILLI_CHECK_EQ(domain_fan_in(facts, "evaluation"), std::size_t{1});
    facts.missing = {{.code = "anatomia_hotspots_unavailable", .reason = ""},
                     {.code = "anatomia_graph_unavailable", .reason = ""}};
    const auto used = missing_for(facts, {"anatomia_graph_unavailable"});
    LAPILLI_CHECK_EQ(used.size(), std::size_t{1});
    LAPILLI_CHECK_EQ(used.front().code, std::string("anatomia_graph_unavailable"));
}

LAPILLI_TEST("危険度: 分からないものを安全と読まない") {
    LAPILLI_CHECK_EQ(normalize_fan_in(200, 100), 1.0);
    LAPILLI_CHECK_EQ(normalize_fan_in(10, 0), 0.2);
    LAPILLI_CHECK_EQ(normalize_hotspot(0, 50), 0.2);
    DegradeInput input{.max_fan_in = 200,
                       .fan_in_reference = 100,
                       .hotspot_hits = 50,
                       .hotspot_total = 50,
                       .regression_coverage = std::nullopt,
                       .layer_mismatch_ratio = 1,
                       .required_checks = {},
                       .registered_tests = 12,
                       .open_proposals = {},
                       .missing = {}};
    LAPILLI_CHECK_EQ(assess_degrade_risk(input).risk, 0.5);
    input.regression_coverage = 0;
    LAPILLI_CHECK_EQ(assess_degrade_risk(input).risk, 1.0);
    input.regression_coverage = 1;
    LAPILLI_CHECK_EQ(assess_degrade_risk(input).risk, 0.0);
    input.open_proposals = {
        {.domain = "core", .proposal = {.rule = "god-module", .action = "split"}}};
    LAPILLI_CHECK(assess_degrade_risk(input).repay_first.front().kind == "refactoring");
    // 全部の検査が要るのに回帰テストが 1 件も無ければ、ほかがどうでも上限にする
    input.required_checks = {"spec_requirements"};
    input.registered_tests = 0;
    const auto untested = assess_degrade_risk(input);
    LAPILLI_CHECK_EQ(untested.risk, 1.0);
    LAPILLI_CHECK(untested.repay_first.front().kind == "test");
}

LAPILLI_TEST("見送り: 線ちょうどから見送り、理由と先に返すものを書く") {
    const auto with_risk = [](double risk) {
        return std::optional(initiative::DegradeRisk{
            .risk = risk,
            .fan_in = 1,
            .hotspot = 1,
            .layer_mismatch = 1,
            .required_checks = {},
            .repay_first = {{.kind = "test", .label = "回帰テストが無い", .detail = ""}},
            .missing = {}});
    };
    const auto reasons = rules::defer_reasons(with_risk(0.7), 0.7);
    LAPILLI_CHECK_EQ(reasons.front(),
                     std::string("デグレード危険度 0.70 が見送り閾値 0.70 を超えた"));
    LAPILLI_CHECK_EQ(reasons.back(), std::string("先に返済: 回帰テストが無い"));
    LAPILLI_CHECK(rules::defer_reasons(with_risk(0.69), 0.7).empty());
    LAPILLI_CHECK(rules::defer_reasons(std::nullopt, 0).empty());
}

LAPILLI_TEST("凡庸さ: 重なりが大きく、当たった数が多いほど上がる") {
    const std::vector<rules::KnownPattern> patterns{
        {.source = "ludus", .name = "回避", .text = "dodge-roll 回避ローリング iframe 無敵時間"},
        {.source = "ludus", .name = "所持品", .text = "inventory インベントリ 所持品 管理 slot"},
        {.source = "discutere", .name = "コンボ", .text = "combo コンボ 連携 攻撃"}};
    const auto assess = [&](std::string_view text) {
        return rules::assess_banality(text, patterns, 20, {});
    };
    const auto none = assess("観測者の視線に応じて地形が書き換わる");
    LAPILLI_CHECK(none.matches.empty() && none.penalty == 0);
    const std::string dodge = "dodge-roll 回避ローリング iframe 無敵時間 ";
    const auto one = assess(dodge);
    LAPILLI_CHECK_EQ(one.matches.front().pattern, std::string("回避"));
    LAPILLI_CHECK_EQ(one.banality, 0.2);
    LAPILLI_CHECK_EQ(one.penalty, 4.0);
    LAPILLI_CHECK(assess(dodge + "combo コンボ 連携 攻撃").banality > one.banality);
    LAPILLI_CHECK(has_code(rules::assess_banality("x", {}, 20, {}).missing,
                           "banality_no_reference_patterns"));
}

LAPILLI_TEST("総合点と確からしさ") {
    const runtime::AxisWeights weights;
    LAPILLI_CHECK_EQ(aggregate::total_score(axes_of(80), weights, 12.5), 67.5);
    LAPILLI_CHECK_EQ(aggregate::total_score(axes_of(10), weights, 100), 0.0);
    LAPILLI_CHECK(is_near(aggregate::confidence(axes_of(50, 0.5), false), std::pow(0.5, 5)));
    LAPILLI_CHECK_EQ(aggregate::confidence(axes_of(50), true), 0.5);
    LAPILLI_CHECK_EQ(aggregate::confidence({}, false), 0.0);
}

LAPILLI_TEST("判定: 見送りが先、go には象限 I の過半が要る") {
    using enum initiative::Verdict;
    const initiative::QuadrantCounts majority{.i = 3, .ii = 1};
    const initiative::QuadrantCounts split{.i = 1, .ii = 1, .iii = 1, .iv = 1};
    LAPILLI_CHECK(aggregate::decide_verdict(100, true, majority) == Defer);
    LAPILLI_CHECK(aggregate::decide_verdict(70, false, majority) == Go);
    LAPILLI_CHECK(aggregate::decide_verdict(90, false, split) == Conditional);
    LAPILLI_CHECK(aggregate::decide_verdict(90, false, std::nullopt) == Conditional);
    LAPILLI_CHECK(aggregate::decide_verdict(49.9, false, majority) == NoGo);
}

LAPILLI_TEST("条件には、取れなかったものと減点の理由を並べる") {
    auto axes = axes_of(60);
    axes.front().missing.push_back({.code = "genius_unconfigured", .reason = "Genius が未設定"});
    const std::vector<initiative::Missing> rule{{.code = "x", .reason = "パターンを参照できない"}};
    const auto conditions =
        aggregate::conditions(axes, std::vector<std::string>{"discussion 軸が 40 点"}, rule);
    LAPILLI_CHECK(conditions.front().find("Genius が未設定") != std::string::npos);
    LAPILLI_CHECK(std::ranges::find(conditions, "discussion 軸が 40 点") != conditions.end());
    LAPILLI_CHECK(
        std::ranges::find(conditions, "種別ルールの欠損を埋める: パターンを参照できない") !=
        conditions.end());
}

LAPILLI_TEST("触るドメインは、表記ゆれを無視して検出ドメインに寄せる") {
    const llm::Ask ask = [](const std::string&) -> support::Expected<std::string> {
        return std::string(R"({"domains":["player move"," Player-Move ","weather","",null]})");
    };
    const std::vector<std::string> known{"PlayerMove", "enemy"};
    const TargetResolution made =
        resolve_targets(ask, {.title = "題", .project = "p", .body = "文"}, known);
    LAPILLI_CHECK_EQ(made.targets.size(), std::size_t{3});
    LAPILLI_CHECK_EQ(*made.targets[0].matched, std::string("PlayerMove"));
    LAPILLI_CHECK(!made.targets[1].matched);
    LAPILLI_CHECK_EQ(made.targets[2].raw, std::string("null"));
    const llm::Ask broken = [](const std::string&) -> support::Expected<std::string> {
        return std::string("分かりません");
    };
    LAPILLI_CHECK(
        has_code(resolve_targets(broken, {}, known).missing, "llm_domain_extraction_failed"));
}
