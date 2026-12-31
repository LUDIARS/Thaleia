// Domain: evaluation
#include "initiative/types.h"

#include "support/json_shape.h"
#include "support/number.h"

#include <portus/text.hpp>
#include <portus/util.hpp>
#include <portus/web/text/lower_case.hpp>

#include <algorithm>
#include <cstddef>

namespace thaleia::initiative {
namespace {

using portus::Json;

template <class Item, class ToJson>
    requires std::invocable<ToJson, const Item&>
Json list_json(const std::vector<Item>& items, ToJson to_json) {
    Json::Array list;
    list.reserve(items.size());
    for (const Item& item : items) list.push_back(to_json(item));
    return list;
}

Json texts_json(const std::vector<std::string>& texts) {
    return list_json(texts, [](const std::string& text) { return Json(text); });
}

template <class T>
Json nullable(const std::optional<T>& value) {
    return value ? Json(*value) : Json();
}

Json missing_json(const Missing& missing) {
    return Json::object({{"code", missing.code}, {"reason", missing.reason}});
}

Json evidence_json(const Evidence& evidence) {
    Json json = Json::object({{"source", evidence.source}, {"label", evidence.label}});
    if (evidence.detail) json.set("detail", *evidence.detail);
    if (evidence.url) json.set("url", *evidence.url);
    return json;
}

Json axis_json(const AxisResult& axis) {
    return Json::object({{"axis", axis_name(axis.axis)},
                         {"score", axis.score},
                         {"confidence", axis.confidence},
                         {"evidence", list_json(axis.evidence, evidence_json)},
                         {"missing", list_json(axis.missing, missing_json)}});
}

Json persona_json(const PersonaEvaluation& persona) {
    const auto utterance_json = [](const Utterance& utterance) {
        return Json::object({{"id", utterance.id},
                             {"content", utterance.content},
                             {"agree", nullable(utterance.agree)},
                             {"score", nullable(utterance.score)}});
    };
    return Json::object({{"personaId", persona.persona_id},
                         {"displayName", persona.display_name},
                         {"traits", texts_json(persona.traits)},
                         {"feasibility", persona.feasibility},
                         {"experienceValue", persona.experience_value},
                         {"quadrant", quadrant_name(persona.quadrant)},
                         {"breakdown", Json::object({{"opinion", persona.opinion},
                                                     {"consensus", persona.consensus},
                                                     {"traitFit", persona.trait_fit}})},
                         {"internal", persona.internal},
                         {"threshold", persona.threshold},
                         {"pass", persona.is_pass},
                         {"utterances", list_json(persona.utterances, utterance_json)}});
}

Json discussion_json(const DiscussionDetail& detail) {
    const QuadrantCounts& counts = detail.quadrant_counts;
    return Json::object(
        {{"gapId", detail.gap_id},
         {"personas", list_json(detail.personas, persona_json)},
         {"quadrantCounts",
          Json::object(
              {{"I", counts.i}, {"II", counts.ii}, {"III", counts.iii}, {"IV", counts.iv}})},
         {"majorityBonus", detail.majority_bonus},
         {"topOpponentPenalty", detail.top_opponent_penalty},
         {"topOpponents", texts_json(detail.top_opponents)}});
}

Json banality_json(const BanalityResult& result) {
    const auto match_json = [](const PatternMatch& match) {
        return Json::object({{"source", match.source},
                             {"pattern", match.pattern},
                             {"similarity", match.similarity}});
    };
    return Json::object({{"banality", result.banality},
                         {"penalty", result.penalty},
                         {"matches", list_json(result.matches, match_json)},
                         {"method", "token-overlap"},
                         {"missing", list_json(result.missing, missing_json)}});
}

Json degrade_json(const DegradeRisk& result) {
    const auto repay_json = [](const RepayItem& item) {
        return Json::object({{"kind", item.kind}, {"label", item.label}, {"detail", item.detail}});
    };
    return Json::object(
        {{"risk", result.risk},
         {"breakdown", Json::object({{"fanIn", result.fan_in},
                                     {"hotspot", result.hotspot},
                                     {"regressionCoverage", result.regression_coverage},
                                     {"layerMismatch", result.layer_mismatch}})},
         {"requiredChecks", texts_json(result.required_checks)},
         {"repayFirst", list_json(result.repay_first, repay_json)},
         {"missing", list_json(result.missing, missing_json)}});
}

std::optional<std::string> present_text(const Json& value) {
    return value.is_null() || value.as_string().empty() ? std::nullopt
                                                        : std::optional(value.as_string());
}

double axis_score(const Json& evaluation, std::string_view axis) {
    for (const Json& result : evaluation.at("axes").items())
        if (result.at("axis").as_string() == axis) return result.at("score").as_number();
    return 0;
}

// 英数字のほかは - 1 つにまとめる。何も残らなければ default
std::string slug(std::string_view title) {
    std::string made;
    for (const char c : portus::web::js::to_lower_case(title)) {
        const bool is_kept = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (is_kept) {
            made += c;
        } else if (!made.ends_with('-')) {
            made += '-';
        }
    }
    if (made.starts_with('-')) made.erase(0, 1);
    if (made.ends_with('-')) made.pop_back();
    return made.empty() ? "default" : made;
}

std::string alphanumeric(std::string_view text) {
    std::string kept;
    for (const char c : portus::to_lower(text))
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) kept += c;
    return kept;
}

} // namespace

std::string_view kind_name(Kind kind) {
    return kind == Kind::NewContent ? "new-content" : "improvement";
}

std::optional<Kind> kind_from(std::string_view name) {
    if (name == "new-content") return Kind::NewContent;
    if (name == "improvement") return Kind::Improvement;
    return std::nullopt;
}

std::string_view axis_name(Axis axis) {
    switch (axis) {
        case Axis::Ux: return "ux";
        case Axis::Cost: return "cost";
        case Axis::AiFeasibility: return "ai-feasibility";
        case Axis::Domain: return "domain";
        case Axis::Discussion: return "discussion";
    }
    return {};
}

double weight_of(const runtime::AxisWeights& weights, Axis axis) {
    switch (axis) {
        case Axis::Ux: return weights.ux;
        case Axis::Cost: return weights.cost;
        case Axis::AiFeasibility: return weights.ai_feasibility;
        case Axis::Domain: return weights.domain;
        case Axis::Discussion: return weights.discussion;
    }
    return 0;
}

std::string_view verdict_name(Verdict verdict) {
    switch (verdict) {
        case Verdict::Go: return "go";
        case Verdict::Conditional: return "conditional";
        case Verdict::Defer: return "defer";
        case Verdict::NoGo: return "no-go";
    }
    return {};
}

std::string_view quadrant_name(Quadrant quadrant) {
    switch (quadrant) {
        case Quadrant::I: return "I";
        case Quadrant::II: return "II";
        case Quadrant::III: return "III";
        case Quadrant::IV: return "IV";
    }
    return {};
}

std::optional<InitiativeId> InitiativeId::parse(std::string_view text) {
    constexpr std::size_t kMaxLength = 128;
    const auto is_word = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); };
    if (text.empty() || text.size() > kMaxLength || !is_word(text.front())) return std::nullopt;
    if (!std::ranges::all_of(text, [&](char c) { return is_word(c) || c == '-'; }))
        return std::nullopt;
    return InitiativeId(std::string(text));
}

InitiativeId InitiativeId::make(std::string_view title, std::string_view now,
                                std::string_view uuid) {
    constexpr std::size_t kMaxTitle = 48;
    constexpr std::size_t kSuffix = 12;
    return InitiativeId(slug(title).substr(0, kMaxTitle) + "-" + alphanumeric(now) + "-" +
                        alphanumeric(uuid).substr(0, kSuffix));
}

InitiativeInput input_from(const Json& initiative) {
    return {.title = support::text_or(initiative.at("title")),
            .kind = kind_from(initiative.at("kind").as_string()).value_or(Kind::NewContent),
            .project = support::text_or(initiative.at("project")),
            .body = support::text_or(initiative.at("body")),
            .gap_id = present_text(initiative.at("discutere").at("gapId")),
            .game_id = present_text(initiative.at("ludus").at("gameId")),
            .repo_path = present_text(initiative.at("repoPath"))};
}

Json weights_json(const runtime::AxisWeights& weights) {
    Json json = Json::object();
    for (const Axis axis : kAxes) json.set(std::string(axis_name(axis)), weight_of(weights, axis));
    return json;
}

Json evaluation_json(const Evaluation& evaluation) {
    return Json::object(
        {{"initiativeId", evaluation.initiative_id},
         {"title", evaluation.title},
         {"kind", kind_name(evaluation.kind)},
         {"project", evaluation.project},
         {"evaluatedAt", evaluation.evaluated_at},
         {"axes", list_json(evaluation.axes, axis_json)},
         {"discussion", evaluation.discussion ? discussion_json(*evaluation.discussion) : Json()},
         {"banality", evaluation.banality ? banality_json(*evaluation.banality) : Json()},
         {"degrade", evaluation.degrade ? degrade_json(*evaluation.degrade) : Json()},
         {"total", evaluation.total},
         {"verdict", verdict_name(evaluation.verdict)},
         {"confidence", evaluation.confidence},
         {"reasons", texts_json(evaluation.reasons)},
         {"conditions", texts_json(evaluation.conditions)},
         {"weights", weights_json(evaluation.weights)}});
}

Json evaluation_diff(const Json& previous, const Json& latest) {
    if (latest.is_null()) return {};
    if (previous.is_null()) { // 初回
        return Json::object({{"previousAt", Json()},
                             {"totalDelta", Json()},
                             {"verdictChanged", false},
                             {"axisDeltas", Json::array()}});
    }
    Json::Array deltas;
    for (const Axis axis : kAxes) {
        const std::string_view name = axis_name(axis);
        const double delta = axis_score(latest, name) - axis_score(previous, name);
        deltas.push_back(Json::object({{"axis", name}, {"delta", support::round_to_tenth(delta)}}));
    }
    const double total = latest.at("total").as_number() - previous.at("total").as_number();
    return Json::object({{"previousAt", previous.at("evaluatedAt")},
                         {"totalDelta", support::round_to_tenth(total)},
                         {"verdictChanged", previous.at("verdict") != latest.at("verdict")},
                         {"axisDeltas", std::move(deltas)}});
}

} // namespace thaleia::initiative
