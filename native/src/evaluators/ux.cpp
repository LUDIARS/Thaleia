// Domain: evaluation
#include "evaluators/ux.h"

#include "evaluators/axis.h"
#include "evaluators/targets.h"
#include "support/expected.h"
#include "support/json_shape.h"
#include "support/number.h"

#include <algorithm>
#include <utility>

namespace thaleia::evaluators {
namespace {

using initiative::MissingList;
using portus::Json;
using support::Expected;
using support::number_or_zero;
using support::number_text;
using support::text_or;

using TextList = std::vector<std::string>;

std::string joined(const TextList& texts, std::string_view separator, std::size_t limit) {
    std::string line;
    for (std::size_t i = 0; i < std::min(texts.size(), limit); ++i) {
        if (i > 0) line += separator;
        line += texts[i];
    }
    return line;
}

// 既存の画面とシーンの名前。「既存の UX との整合」を採点する足場
TextList load_surfaces(const Context& context, MissingList& missing) {
    const auto& anatomia = context.upstreams.anatomia;
    if (!anatomia) {
        missing.push_back(unconfigured("anatomia", "ANATOMIA_BASE_URL"));
        return {};
    }
    TextList names;
    const auto add = [&](const Expected<TextList>& found, std::string_view code) {
        if (!found) {
            missing.push_back(missing_from(code, found.error()));
            return;
        }
        for (const std::string& name : *found)
            if (std::ranges::find(names, name) == names.end()) names.push_back(name);
    };
    add(anatomia->screen_names(context.initiative.project), "anatomia_screens_unavailable");
    add(anatomia->scene_names(context.initiative.project), "anatomia_scenes_unavailable");
    return names;
}

// Augur が「この変更に要る」と返した検査を、体験の制約として LLM に渡す
TextList load_constraints(const Context& context, MissingList& missing) {
    const auto& augur = context.upstreams.augur;
    if (!augur) {
        missing.push_back(unconfigured("augur", "AUGUR_BIN"));
        return {};
    }
    if (!context.initiative.repo_path) {
        missing.push_back({.code = "augur_repo_path_missing",
                           .reason = "施策に repoPath が無いため Augur の体験制約を引けない"});
        return {};
    }
    const auto stages =
        augur->required_stages(*context.initiative.repo_path, context.initiative.title,
                               {.changed_files = 1, .runtime_surface = "ui"});
    if (!stages) {
        missing.push_back(missing_from("augur_review_plan_unavailable", stages.error()));
        return {};
    }
    TextList constraints;
    for (const clients::RequiredStage& stage : *stages)
        constraints.push_back(stage.id + ": " + stage.reason);
    return constraints;
}

std::string prompt_for(const initiative::InitiativeInput& initiative, const TextList& surfaces,
                       const TextList& constraints) {
    constexpr std::size_t kMaxSurfaces = 200;
    constexpr std::size_t kMaxBody = 20'000;
    return "あなたは UX レビュアーです。 次の企画を 4 観点で 0..100 点で採点してください。\n"
           "観点: 導線の一貫性 / 学習コスト (低いほど高得点) / 既存 UX との整合 / "
           "体験の意図が言語化されているか。\n"
           "あわせて「意図された体験 (intended affect)」を 1〜2 文で抽出し、\n"
           "体験の予算 (応答時間などの制約) と企画が矛盾する場合はその矛盾を挙げてください。\n"
           "\n"
           "# 既存のシーン/画面 (" +
           std::to_string(surfaces.size()) + " 件)\n" +
           (surfaces.empty() ? "(未取得)" : joined(surfaces, ", ", kMaxSurfaces)) +
           "\n\n# 体験の制約 (Augur が要求した検査)\n" +
           (constraints.empty() ? "(なし)" : joined(constraints, "\n", constraints.size())) +
           "\n\n# 企画\n" + initiative_for_prompt(initiative, kMaxBody) +
           "\n\n# 出力\n"
           "JSON のみ。 説明文は書かないでください。\n"
           R"({"flowConsistency":0,"learningCost":0,"existingFit":0,"intentClarity":0,)"
           "\n"
           R"( "intendedAffect":"...","conflicts":[{"constraint":"...","detail":"..."}]})";
}

// LLM の答えを読み、input の採点、意図、食い違いを埋める
Expected<bool> read_answer(const Json& answer, UxInput& input) {
    support::ShapeReader shape;
    std::vector<ExperienceConflict> conflicts;
    for (const Json& row : shape.items(answer.at("conflicts"))) {
        std::string constraint = text_or(shape.member(row, "constraint"));
        if (!constraint.empty())
            conflicts.push_back(
                {.constraint = std::move(constraint), .detail = text_or(row.at("detail"))});
    }
    if (shape.is_broken()) return support::failure("TypeError");
    input.scores = {.flow_consistency = number_or_zero(answer.at("flowConsistency")),
                    .learning_cost = number_or_zero(answer.at("learningCost")),
                    .existing_fit = number_or_zero(answer.at("existingFit")),
                    .intent_clarity = number_or_zero(answer.at("intentClarity"))};
    if (answer.at("intendedAffect").is_string())
        input.intended_affect = answer.at("intendedAffect").as_string();
    input.conflicts = std::move(conflicts);
    return true;
}

Expected<bool> ask_rubric(const Context& context, const TextList& surfaces,
                          const TextList& constraints, UxInput& input) {
    const Expected<Json> answer =
        llm::ask_json(context.upstreams.ask, prompt_for(context.initiative, surfaces, constraints));
    if (!answer) return support::Unexpected(answer.error());
    return read_answer(*answer, input);
}

} // namespace

double weighted_rubric(const UxRubric& scores) {
    // 「意図された体験」は議論の種になるので、重めに置く
    constexpr double kFlow = 0.3;
    constexpr double kLearning = 0.2;
    constexpr double kFit = 0.25;
    constexpr double kIntent = 0.25;
    return (clamp_score(scores.flow_consistency) * kFlow) +
           (clamp_score(scores.learning_cost) * kLearning) +
           (clamp_score(scores.existing_fit) * kFit) +
           (clamp_score(scores.intent_clarity) * kIntent);
}

initiative::AxisResult score_ux(UxInput input) {
    constexpr double kConflictPenalty = 8;
    constexpr std::size_t kSignals = 3; // LLM の採点、既存の画面、体験の制約
    initiative::EvidenceList evidence;
    double score = kNeutralScore;
    if (input.scores) {
        const UxRubric& rubric = *input.scores;
        score = weighted_rubric(rubric);
        evidence.push_back({.source = "llm",
                            .label = "ルーブリック採点 " + number_text(clamp_score(score)) + " 点",
                            .detail = "導線 " + number_text(rubric.flow_consistency) +
                                      " / 学習コスト " + number_text(rubric.learning_cost) +
                                      " / 既存整合 " + number_text(rubric.existing_fit) +
                                      " / 意図の言語化 " + number_text(rubric.intent_clarity)});
    }
    if (input.intended_affect && !input.intended_affect->empty())
        evidence.push_back(
            {.source = "llm", .label = "意図された体験", .detail = input.intended_affect});
    if (input.known_surfaces > 0) {
        evidence.push_back(
            {.source = "anatomia",
             .label = "既存シーン/画面 " + std::to_string(input.known_surfaces) + " 件を参照",
             .detail = "既存 UX との整合はこの集合を前提に採点している"});
    }
    for (const ExperienceConflict& conflict : input.conflicts) {
        score -= kConflictPenalty;
        evidence.push_back({.source = "augur",
                            .label = "体験制約と矛盾: " + conflict.constraint,
                            .detail = conflict.detail});
    }
    return make_axis_result({.axis = initiative::Axis::Ux,
                             .score = score,
                             .signals = kSignals,
                             .evidence = std::move(evidence),
                             .missing = std::move(input.missing)});
}

UxOutcome evaluate_ux(const Context& context) {
    UxInput input;
    const TextList surfaces = load_surfaces(context, input.missing);
    const TextList constraints = load_constraints(context, input.missing);
    input.known_surfaces = surfaces.size();
    const Expected<bool> asked = ask_rubric(context, surfaces, constraints, input);
    if (!asked) input.missing.push_back(missing_from("llm_ux_rubric_failed", asked.error()));
    std::optional<std::string> affect = input.intended_affect;
    return {.axis = score_ux(std::move(input)), .intended_affect = std::move(affect)};
}

} // namespace thaleia::evaluators
