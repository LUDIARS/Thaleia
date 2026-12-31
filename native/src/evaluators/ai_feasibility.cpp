// Domain: evaluation
#include "evaluators/ai_feasibility.h"

#include "evaluators/axis.h"
#include "links/deeplink.h"
#include "support/expected.h"
#include "support/json_shape.h"
#include "support/number.h"

#include <portus/web/text/coerce.hpp>
#include <portus/web/text/lower_case.hpp>
#include <portus/web/text/text.hpp>

#include <algorithm>
#include <array>
#include <unordered_set>
#include <utility>

namespace thaleia::evaluators {
namespace {

using initiative::MissingList;
using portus::Json;
using support::Expected;
using support::number_or_zero;

constexpr double kNeutralSignal = 0.5;

double average_unit(std::span<const double> values) {
    double sum = 0;
    for (const double value : values) sum += clamp_unit(value);
    return clamp_unit(sum / static_cast<double>(values.size()));
}

std::string percent(double value) {
    constexpr double kFull = 100;
    return support::rounded_text(clamp_unit(value) * kFull) + "%";
}

std::string numbered(const std::vector<std::string>& steps) {
    std::string line;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        if (i > 0) line += " / ";
        line += std::to_string(i + 1) + ". " + steps[i];
    }
    return line;
}

std::string prompt_for(const initiative::InitiativeInput& initiative) {
    constexpr std::size_t kMaxBody = 20'000;
    return "あなたは実装委託の受け手です。 次の企画を AI "
           "に一発で実装させられるかを判定してください。\n"
           "3 つの観点をそれぞれ 0..1 で採点します: 受け入れ条件があるか / "
           "画面遷移が書かれているか / データ項目が書かれているか。\n"
           "あわせて、 委託する場合の分割案を挙げてください。 分割は MVP を作らず、\n"
           "設計済み機能をフルセットで実装・配線・テストする単位にしてください。\n"
           "\n"
           "# 企画\n" +
           initiative_for_prompt(initiative, kMaxBody) +
           "\n\n# 出力\n"
           "JSON のみ。 説明文は書かないでください。\n"
           R"({"acceptance":0,"screenFlow":0,"dataFields":0,"splitPlan":["...","..."]})";
}

void ask_specificity(const Context& context, FeasibilityInput& input) {
    const Expected<Json> answer =
        llm::ask_json(context.upstreams.ask, prompt_for(context.initiative));
    if (!answer) {
        input.missing.push_back(missing_from("llm_specificity_failed", answer.error()));
        return;
    }
    input.specificity = {.acceptance = number_or_zero(answer->at("acceptance")),
                         .screen_flow = number_or_zero(answer->at("screenFlow")),
                         .data_fields = number_or_zero(answer->at("dataFields"))};
    for (const Json& step : answer->at("splitPlan").items())
        input.split_plan.push_back(portus::web::js::to_string(step));
}

std::optional<double> load_test_quota(const Context& context, std::span<const DomainTarget> targets,
                                      MissingList& missing) {
    const auto& augur = context.upstreams.augur;
    if (!augur) {
        missing.push_back(unconfigured("augur", "AUGUR_BIN"));
        return std::nullopt;
    }
    if (!context.initiative.repo_path) {
        missing.push_back({.code = "augur_repo_path_missing",
                           .reason = "施策に repoPath が無いため Augur の登録テストを引けない"});
        return std::nullopt;
    }
    const auto tests = augur->tests(*context.initiative.repo_path);
    if (!tests) {
        missing.push_back(missing_from("augur_tests_unavailable", tests.error()));
        return std::nullopt;
    }
    return test_coverage(count_active_tests(*tests, targets), targets);
}

std::vector<PriorJudgment> load_priors(const Context& context, MissingList& missing) {
    constexpr std::size_t kMaxBody = 8000;
    const auto& genius = context.upstreams.genius;
    if (!genius) {
        missing.push_back(unconfigured("genius", "GENIUS_BASE_URL"));
        return {};
    }
    const initiative::InitiativeInput& initiative = context.initiative;
    const auto cards = genius->query(initiative.title + "\n" +
                                     portus::web::js::slice_units(initiative.body, kMaxBody));
    if (!cards) {
        missing.push_back(missing_from("genius_query_unavailable", cards.error()));
        return {};
    }
    std::vector<PriorJudgment> priors;
    for (const clients::GeniusCard& card : *cards) {
        priors.push_back({.situation = card.situation,
                          .judgment = card.judgment,
                          .is_negative = is_negative_judgment(card.judgment) ||
                                         is_negative_judgment(card.rationale),
                          .url = links::genius_card_url(context.config.genius_web_url, card.id)});
    }
    return priors;
}

} // namespace

double scaffolding_signal(std::optional<double> spec_link_density,
                          std::optional<double> test_quota_fill) {
    std::vector<double> values;
    if (spec_link_density) values.push_back(*spec_link_density);
    if (test_quota_fill) values.push_back(*test_quota_fill);
    return values.empty() ? kNeutralSignal : average_unit(values);
}

double priors_signal(std::span<const PriorJudgment> priors) {
    if (priors.empty()) return kNeutralSignal;
    const auto positive = std::ranges::count_if(
        priors, [](const PriorJudgment& prior) { return !prior.is_negative; });
    return clamp_unit(static_cast<double>(positive) / static_cast<double>(priors.size()));
}

bool is_negative_judgment(std::string_view text) {
    constexpr std::array<std::string_view, 7> kWords{"見送",   "却下",  "やらない", "中止",
                                                     "不採用", "defer", "reject"};
    const std::string lower = portus::web::js::to_lower_case(text);
    return std::ranges::any_of(kWords, [&](std::string_view word) { return lower.contains(word); });
}

std::optional<double> spec_link_density(const ProjectFacts& facts,
                                        std::span<const DomainTarget> targets) {
    if (!facts.spec_links || !facts.graph) return std::nullopt;
    std::unordered_set<std::string_view> anchors;
    for (const DomainTarget& target : targets) {
        if (!target.matched) continue;
        for (const std::string& anchor : facts.implementors.of(*target.matched))
            anchors.insert(anchor);
    }
    if (anchors.empty()) return std::nullopt;
    std::unordered_set<std::string_view> linked_from;
    for (const clients::SpecLink& link : *facts.spec_links) linked_from.insert(link.from);
    const auto linked =
        std::ranges::count_if(facts.graph->nodes, [&](const clients::GraphNode& node) {
            return anchors.contains(node.id) &&
                   (linked_from.contains(node.id) ||
                    (!node.path.empty() && linked_from.contains(node.path)));
        });
    return static_cast<double>(linked) / static_cast<double>(anchors.size());
}

initiative::AxisResult score_ai_feasibility(FeasibilityInput input) {
    constexpr double kSpecificityWeight = 0.4;
    constexpr double kScaffoldingWeight = 0.4;
    constexpr double kPriorsWeight = 0.2;
    constexpr double kFull = 100;
    constexpr double kNegativePenalty = 10;
    constexpr std::size_t kSignals = 4; // 具体性、spec-link、Augur のテスト、Genius
    initiative::EvidenceList evidence;

    double specificity = kNeutralSignal;
    if (input.specificity) {
        const Specificity& read = *input.specificity;
        specificity = average_unit(std::array{read.acceptance, read.screen_flow, read.data_fields});
        evidence.push_back({.source = "llm",
                            .label = "仕様の具体性 " + percent(specificity),
                            .detail = "受け入れ条件 " + percent(read.acceptance) + " / 画面遷移 " +
                                      percent(read.screen_flow) + " / データ項目 " +
                                      percent(read.data_fields)});
    }
    if (input.spec_link_density) {
        evidence.push_back({.source = "anatomia",
                            .label = "spec-link 密度 " + percent(*input.spec_link_density),
                            .detail = "触るドメインの実装関数のうち仕様節に結びついている割合"});
    }
    if (input.test_quota_fill) {
        evidence.push_back({.source = "augur",
                            .label = "テスト登録の充足率 " + percent(*input.test_quota_fill),
                            .detail = "per-domain quota に対する active テストの割合"});
    }
    double score =
        kFull *
        ((kSpecificityWeight * specificity) +
         (kScaffoldingWeight * scaffolding_signal(input.spec_link_density, input.test_quota_fill)) +
         (kPriorsWeight * priors_signal(input.priors)));
    for (const bool is_negative : {true, false}) { // 見送りを先に並べる
        for (const PriorJudgment& prior : input.priors) {
            if (prior.is_negative != is_negative) continue;
            if (is_negative) score -= kNegativePenalty;
            evidence.push_back(
                {.source = "genius",
                 .label = (is_negative ? "過去に見送った判断が当たった: " : "近い過去判断: ") +
                          prior.situation,
                 .detail = prior.judgment,
                 .url = prior.url});
        }
    }
    if (!input.split_plan.empty()) {
        evidence.push_back({.source = "llm",
                            .label = "委託する場合の分割案 (フルセット)",
                            .detail = numbered(input.split_plan)});
    }
    return make_axis_result({.axis = initiative::Axis::AiFeasibility,
                             .score = score,
                             .signals = kSignals,
                             .evidence = std::move(evidence),
                             .missing = std::move(input.missing)});
}

initiative::AxisResult evaluate_ai_feasibility(const Context& context, const ProjectFacts& facts,
                                               const TargetResolution& resolution) {
    FeasibilityInput input;
    input.missing = resolution.missing;
    append(input.missing,
           missing_for(facts, {"anatomia_domains_unavailable", "anatomia_domain_view_unavailable",
                               "anatomia_graph_unavailable", "anatomia_spec_links_unavailable"}));
    ask_specificity(context, input);
    input.spec_link_density = spec_link_density(facts, resolution.targets);
    if (!input.spec_link_density && facts.spec_links) {
        input.missing.push_back(
            {.code = "spec_link_density_unavailable",
             .reason = "触るドメインの実装アンカーが解決できず spec-link 密度を出せない"});
    }
    input.test_quota_fill = load_test_quota(context, resolution.targets, input.missing);
    input.priors = load_priors(context, input.missing);
    return score_ai_feasibility(std::move(input));
}

} // namespace thaleia::evaluators
