// Domain: discussion-matrix
#include "evaluators/discussion/engine.h"

#include "evaluators/axis.h"
#include "evaluators/discussion/persona_score.h"
#include "evaluators/targets.h"
#include "links/deeplink.h"
#include "store/json_file.h"
#include "support/expected.h"
#include "support/number.h"

#include <lapilli/fs.hpp>

#include <portus/text.hpp>
#include <portus/web/text/coerce.hpp>
#include <portus/web/text/text.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

namespace thaleia::evaluators {
namespace {

using clients::PersonaConsensus;
using initiative::MissingList;
using portus::Json;
using portus::web::js::slice_units;
using support::Expected;
using support::number_text;

constexpr std::size_t kSignals = 2; // Discutere の集計、LLM の写像

DiscussionOutcome neutral(MissingList missing, std::optional<std::string> gap_id) {
    DiscussionOutcome outcome{.axis = make_axis_result({.axis = initiative::Axis::Discussion,
                                                        .score = kNeutralScore,
                                                        .signals = kSignals,
                                                        .evidence = {},
                                                        .missing = std::move(missing)}),
                              .detail = std::nullopt};
    // 起票はできている。番号を結果に残さないと、次の評価がまた空の議論を起票する
    if (gap_id) outcome.detail = initiative::DiscussionDetail{.gap_id = *std::move(gap_id)};
    return outcome;
}

// 施策の議論の番号。無ければ起票する
std::optional<std::string> resolve_gap(const Context& context,
                                       const std::optional<std::string>& intended_affect,
                                       MissingList& missing) {
    constexpr std::size_t kMaxBody = 4000;
    const initiative::InitiativeInput& initiative = context.initiative;
    const std::string existing(portus::ecma_trim(initiative.gap_id.value_or("")));
    if (!existing.empty()) return existing;
    const std::string affect = intended_affect && !intended_affect->empty()
                                   ? "意図された体験: " + *intended_affect + "\n\n"
                                   : "";
    const Expected<std::string> created = context.upstreams.discutere->create_gap(
        {.title = initiative.title,
         .description = affect + slice_units(initiative.body, kMaxBody),
         .game_id = initiative.game_id});
    if (created) return *created;
    missing.push_back(missing_from("discutere_gap_creation_failed", created.error()));
    return std::nullopt;
}

struct PersonaMapping {
    double feasibility = 0;
    double experience_value = 0;
    double trait_fit = 0;
    // どちらも 0 は「方向を判定できない」という LLM の答え
    [[nodiscard]] bool is_undecided() const { return feasibility == 0 && experience_value == 0; }
};
using MappingById = std::unordered_map<std::string, PersonaMapping>;

Json digest_of(const std::vector<PersonaConsensus>& personas) {
    constexpr std::size_t kMaxUtterances = 12;
    constexpr std::size_t kMaxContent = 400;
    Json::Array digest;
    for (const PersonaConsensus& persona : personas) {
        Json traits = Json::array();
        for (const std::string& trait : persona.traits) traits.push_back(trait);
        Json utterances = Json::array();
        const std::size_t count = std::min(persona.utterances.size(), kMaxUtterances);
        for (std::size_t i = 0; i < count; ++i)
            utterances.push_back(slice_units(persona.utterances[i].content, kMaxContent));
        digest.push_back(Json::object({{"personaId", persona.persona_id},
                                       {"displayName", persona.display_name},
                                       {"traits", std::move(traits)},
                                       {"utterances", std::move(utterances)}}));
    }
    return digest;
}

std::string prompt_for(const initiative::InitiativeInput& initiative,
                       const std::vector<PersonaConsensus>& personas) {
    constexpr std::size_t kMaxBody = 8000;
    constexpr std::size_t kMaxDigest = 40'000;
    return "あなたは議論の分析者です。 各ペルソナの発話を 2 つの軸へ写像してください。\n"
           "feasibility (実現性): そのペルソナが「作れる / 壊れない」と見ているか。 -1..+1。\n"
           "experienceValue (体験価値): "
           "そのペルソナが「面白い / 意図した体験になる」と見ているか。 -1..+1。\n"
           "traitFit: そのペルソナの traits とこの施策の種別との相性。 0..1。\n"
           "発話が判断材料に乏しいときは 0 (中立) を返してください。\n"
           "\n"
           "# 施策\n" +
           initiative_for_prompt(initiative, kMaxBody) + "\n\n# ペルソナと発話\n" +
           slice_units(digest_of(personas).dump(), kMaxDigest) +
           "\n\n# 出力\n"
           "JSON のみ。 説明文は書かないでください。\n"
           R"({"personas":[{"personaId":"...","feasibility":0,"experienceValue":0,"traitFit":0.5}]})";
}

MappingById map_personas(const Context& context, const std::vector<PersonaConsensus>& personas,
                         MissingList& missing) {
    constexpr const char* kFailed = "llm_persona_mapping_failed";
    MappingById mapping;
    const Expected<Json> answer =
        llm::ask_json(context.upstreams.ask, prompt_for(context.initiative, personas));
    if (!answer) {
        missing.push_back(missing_from(kFailed, answer.error()));
        return mapping;
    }
    const auto is_known = [&](const std::string& id) {
        return std::ranges::any_of(
            personas, [&](const PersonaConsensus& persona) { return persona.persona_id == id; });
    };
    const Json& rows = answer->at("personas");
    bool is_broken = !rows.is_null() && !rows.is_array() && !rows.is_string();
    for (const Json& row : rows.items()) {
        if (row.is_null()) { // ここまでに読めた人は残す
            is_broken = true;
            break;
        }
        const Json& feasibility = row.at("feasibility");
        const Json& value = row.at("experienceValue");
        const Json& fit = row.at("traitFit");
        const std::string& id = row.at("personaId").as_string();
        if (!feasibility.is_number() || !value.is_number() || !fit.is_number() || !is_known(id))
            continue;
        mapping[id] = {.feasibility = feasibility.as_number(),
                       .experience_value = value.as_number(),
                       .trait_fit = fit.as_number()};
    }
    if (is_broken) missing.push_back(missing_from(kFailed, {.name = "TypeError"}));
    return mapping;
}

bool is_file_name(std::string_view text) {
    return !text.empty() && std::ranges::all_of(text, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '.' || c == '_' || c == '-';
    });
}

// data/personas/<id>.json の線。人が書くファイルなので、壊れていても評価は続け、欠損に残す
std::optional<double> threshold_override(const Context& context, const std::string& persona_id,
                                         MissingList& missing) {
    constexpr double kHighest = 100;
    if (!is_file_name(persona_id)) return std::nullopt;
    const Expected<Json> saved = store::read_json(context.data_dir / "personas" /
                                                  lapilli::fs::from_utf8(persona_id + ".json"));
    if (!saved) {
        missing.push_back({.code = "persona_threshold_override_unreadable",
                           .reason = "data/personas/" + persona_id +
                                     ".json を読めないため閾値の上書きを適用しなかった"});
        return std::nullopt;
    }
    const double threshold = portus::web::js::to_number(saved->find("threshold"));
    return threshold >= 0 && threshold <= kHighest ? std::optional(threshold) : std::nullopt;
}

PersonaInput input_of(PersonaConsensus persona, const PersonaMapping& mapped,
                      std::optional<double> threshold) {
    PersonaInput input{.persona_id = std::move(persona.persona_id),
                       .display_name = std::move(persona.display_name),
                       .traits = std::move(persona.traits),
                       .opinion_score = persona.opinion_score,
                       .consensus_score = persona.consensus_score,
                       .trait_fit = mapped.trait_fit,
                       .feasibility = mapped.feasibility,
                       .experience_value = mapped.experience_value,
                       .threshold_override = threshold,
                       .utterances = {}};
    for (clients::DiscussedUtterance& utterance : persona.utterances) {
        input.utterances.push_back({.id = std::move(utterance.id),
                                    .content = std::move(utterance.content),
                                    .agree = utterance.agree,
                                    .score = utterance.score});
    }
    return input;
}

std::string joined(const std::vector<std::string>& names) {
    std::string line;
    for (const std::string& name : names) line += (&name == names.data() ? "" : ", ") + name;
    return line;
}

initiative::EvidenceList evidence_of(const DiscussionScore& result, double majority_bonus,
                                     const Json& gap_url) {
    const auto passed = std::ranges::count_if(
        result.personas, [](const initiative::PersonaEvaluation& each) { return each.is_pass; });
    const initiative::QuadrantCounts& counts = result.quadrant_counts;
    initiative::EvidenceList evidence;
    evidence.push_back({.source = "discutere",
                        .label = "ペルソナ " + std::to_string(result.personas.size()) + " 人中 " +
                                 std::to_string(passed) + " 人が単独で合格",
                        .detail = "象限 I " + std::to_string(counts.i) + " / II " +
                                  std::to_string(counts.ii) + " / III " +
                                  std::to_string(counts.iii) + " / IV " + std::to_string(counts.iv),
                        .url = gap_url});
    if (majority_bonus > 0) {
        evidence.push_back({.source = "thaleia",
                            .label = "象限 I が過半のため +" + number_text(majority_bonus) + " 点",
                            .detail = std::nullopt,
                            .url = gap_url});
    }
    if (result.top_opponent_penalty > 0) {
        evidence.push_back({.source = "thaleia",
                            .label = "内部スコア上位が象限 IV にいるため −" +
                                     number_text(result.top_opponent_penalty) + " 点",
                            .detail = "反対している重要ペルソナ: " + joined(result.top_opponents),
                            .url = gap_url});
    }
    return evidence;
}

} // namespace

DiscussionOutcome evaluate_discussion(const Context& context,
                                      const std::optional<std::string>& intended_affect) {
    MissingList missing;
    if (!context.upstreams.discutere) {
        missing.push_back(unconfigured("discutere", "DISCUTERE_BASE_URL"));
        return neutral(std::move(missing), std::nullopt);
    }
    const std::optional<std::string> gap = resolve_gap(context, intended_affect, missing);
    if (!gap) return neutral(std::move(missing), std::nullopt);

    Expected<std::vector<PersonaConsensus>> found =
        context.upstreams.discutere->persona_consensus(*gap);
    if (!found) {
        missing.push_back(missing_from("discutere_persona_consensus_unavailable", found.error()));
        return neutral(std::move(missing), gap);
    }
    std::vector<PersonaConsensus> personas = *std::move(found);
    if (personas.empty()) {
        missing.push_back({.code = "discutere_no_personas",
                           .reason = "gap " + *gap + " の議論にペルソナの発話がまだ無い"});
        return neutral(std::move(missing), gap);
    }

    const MappingById mapping = map_personas(context, personas, missing);
    std::vector<PersonaInput> inputs;
    std::size_t undecided = 0;
    for (PersonaConsensus& persona : personas) {
        const std::optional<double> threshold =
            threshold_override(context, persona.persona_id, missing);
        const auto mapped = mapping.find(persona.persona_id);
        // 方向の分からない人を (0, 0) で入れると象限 I の票になるので、数えない
        if (mapped == mapping.end() || mapped->second.is_undecided()) {
            ++undecided;
            continue;
        }
        inputs.push_back(input_of(std::move(persona), mapped->second, threshold));
    }
    if (undecided > 0) {
        missing.push_back({.code = "llm_persona_mapping_incomplete",
                           .reason = std::to_string(undecided) +
                                     " 人のペルソナは 2 軸の方向を判定できなかったため象限集計か"
                                     "ら除外した"});
    }

    DiscussionScore result = score_personas(std::move(inputs));
    const bool is_fully_mapped = undecided == 0;
    const double majority_bonus = is_fully_mapped ? result.majority_bonus : 0;
    const Json gap_url = links::discutere_gap_url(context.config.discutere_web_url, *gap);
    initiative::EvidenceList evidence = evidence_of(result, majority_bonus, gap_url);
    if (context.initiative.gap_id != gap) {
        evidence.push_back({.source = "thaleia",
                            .label = "この評価のために議論を起票した",
                            .detail = "gapId=" + *gap,
                            .url = gap_url});
    }
    return {
        .axis = make_axis_result(
            {.axis = initiative::Axis::Discussion,
             .score = std::max(0.0, result.score - result.majority_bonus + majority_bonus),
             .signals = kSignals,
             .evidence = std::move(evidence),
             .missing = std::move(missing)}),
        .detail = initiative::DiscussionDetail{.gap_id = *gap,
                                               .personas = std::move(result.personas),
                                               .quadrant_counts = result.quadrant_counts,
                                               .majority_bonus = majority_bonus,
                                               .top_opponent_penalty = result.top_opponent_penalty,
                                               .top_opponents = std::move(result.top_opponents)},
        .is_fully_mapped = is_fully_mapped};
}

} // namespace thaleia::evaluators
