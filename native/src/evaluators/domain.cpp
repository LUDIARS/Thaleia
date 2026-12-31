// Domain: evaluation
#include "evaluators/domain.h"

#include "evaluators/axis.h"
#include "support/number.h"
#include "text/normalize.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace thaleia::evaluators {
namespace {

using initiative::MissingList;
using text::normalize_name;

std::string describe_mismatch(const LayerStatus& status) {
    if (!status.in_business) return "業務ドメインとして宣言されていない (実装だけが在る)";
    if (!status.in_program) return "プログラムドメインとして検出されていない (仕様だけが在る)";
    return "業務↔プログラムの相互参照が無い (misfit " + support::number_text(status.misfit_count) +
           " 件)";
}

std::string list_proposals(const std::vector<OpenProposal>& proposals) {
    std::string line;
    for (const OpenProposal& proposal : proposals)
        line += (line.empty() ? "" : " / ") + proposal.rule + ": " + proposal.action;
    return line;
}

bool names_domain(const std::vector<std::string>& references, const std::string& id) {
    const std::string key = normalize_name(id);
    return std::ranges::any_of(
        references, [&](const std::string& reference) { return normalize_name(reference) == key; });
}

using ProposalsByDomain = std::unordered_map<std::string, std::vector<OpenProposal>>;
ProposalsByDomain group_proposals(const ProjectFacts& facts) {
    ProposalsByDomain grouped;
    for (const clients::Proposal& proposal : facts.program_view.proposals) {
        if (proposal.is_done) continue;
        for (const std::string& target : proposal.targets)
            grouped[normalize_name(target)].push_back(
                {.rule = proposal.rule, .action = proposal.action});
    }
    return grouped;
}

// 触るドメインの実装が、いくつのホットスポットに当たるか
double count_hotspot_hits(const ProjectFacts& facts, std::span<const DomainTarget> targets) {
    std::unordered_set<std::string_view> anchors;
    for (const DomainTarget& target : targets) {
        if (!target.matched) continue;
        for (const std::string& anchor : facts.implementors.of(*target.matched))
            anchors.insert(anchor);
    }
    std::unordered_set<std::string_view> paths;
    if (facts.graph) {
        for (const clients::GraphNode& node : facts.graph->nodes)
            if (!node.path.empty() && anchors.contains(node.id)) paths.insert(node.path);
    }
    return static_cast<double>(
        std::ranges::count_if(facts.hotspots, [&](const clients::Hotspot& hotspot) {
            return anchors.contains(hotspot.id) || paths.contains(hotspot.path);
        }));
}

// Augur が求める検査と、登録済みの回帰テスト
void load_safety(const Context& context, std::span<const DomainTarget> targets,
                 DegradeInput& input) {
    const auto& augur = context.upstreams.augur;
    if (!augur) {
        input.missing.push_back(unconfigured("augur", "AUGUR_BIN"));
        return;
    }
    if (!context.initiative.repo_path) {
        input.missing.push_back(
            {.code = "augur_repo_path_missing",
             .reason = "施策に repoPath が無いため Augur の回帰テスト状況を引けない"});
        return;
    }
    const std::string& repo = *context.initiative.repo_path;
    const double changed_files = std::max(1.0, static_cast<double>(targets.size()));
    const auto stages =
        augur->required_stages(repo, context.initiative.title,
                               {.changed_files = changed_files, .runtime_surface = "entrypoint"});
    if (stages) {
        for (const clients::RequiredStage& stage : *stages)
            input.required_checks.push_back(stage.id);
    } else {
        input.missing.push_back(missing_from("augur_review_plan_unavailable", stages.error()));
    }
    const auto tests = augur->tests(repo);
    if (tests) {
        input.registered_tests = count_active_tests(*tests, targets);
        input.regression_coverage = test_coverage(input.registered_tests, targets);
    } else {
        input.missing.push_back(missing_from("augur_tests_unavailable", tests.error()));
    }
}

initiative::DegradeRisk assess_degrade(const Context& context, const ProjectFacts& facts,
                                       std::span<const DomainTarget> targets,
                                       std::span<const LayerStatus> statuses) {
    DegradeInput input;
    for (const DomainTarget& target : targets) {
        if (target.matched)
            input.max_fan_in = std::max(input.max_fan_in,
                                        static_cast<double>(domain_fan_in(facts, *target.matched)));
    }
    input.fan_in_reference = static_cast<double>(fan_in_reference(facts));
    input.hotspot_hits = count_hotspot_hits(facts, targets);
    input.hotspot_total = static_cast<double>(facts.hotspots.size());
    input.layer_mismatch_ratio = summarize_consistency(statuses).mismatch_ratio;
    for (const LayerStatus& status : statuses)
        for (const OpenProposal& proposal : status.open_proposals)
            input.open_proposals.push_back({.domain = status.domain, .proposal = proposal});
    load_safety(context, targets, input);
    return assess_degrade_risk(std::move(input));
}

} // namespace

ConsistencySummary summarize_consistency(std::span<const LayerStatus> statuses) {
    ConsistencySummary summary{.total = statuses.size()};
    for (const LayerStatus& status : statuses) {
        if (status.is_mismatched()) ++summary.mismatched;
        summary.open_proposals += status.open_proposals.size();
    }
    if (summary.total > 0)
        summary.mismatch_ratio = clamp_unit(static_cast<double>(summary.mismatched) /
                                            static_cast<double>(summary.total));
    return summary;
}

initiative::AxisResult score_domain(std::span<const LayerStatus> statuses, MissingList missing) {
    constexpr double kFull = 100;
    constexpr double kMismatchPenalty = 15;
    constexpr double kProposalPenalty = 5;
    constexpr double kProposalPenaltyCap = 15;
    constexpr std::size_t kSignals = 3; // 業務のビュー、プログラムのビュー、整理の提案
    AxisDraft draft{.axis = initiative::Axis::Domain,
                    .score = kFull,
                    .signals = kSignals,
                    .evidence = {},
                    .missing = std::move(missing)};
    if (statuses.empty()) {
        draft.score = kNeutralScore; // 根拠の無い満点は出さない
        draft.missing.push_back(
            {.code = "domain_no_target_domain",
             .reason = "企画本文から触るドメインを特定できなかったため二層整合を判定できない"});
        return make_axis_result(std::move(draft));
    }
    std::string names;
    for (const LayerStatus& status : statuses) {
        names += (&status == statuses.data() ? "" : ", ") + status.domain;
        if (status.is_mismatched()) {
            draft.score -= kMismatchPenalty;
            draft.evidence.push_back({.source = "anatomia",
                                      .label = "二層不整合: " + status.domain,
                                      .detail = describe_mismatch(status)});
        }
        const std::size_t open = status.open_proposals.size();
        if (open > 0) {
            draft.score -=
                std::min(kProposalPenaltyCap, static_cast<double>(open) * kProposalPenalty);
            draft.evidence.push_back({.source = "anatomia",
                                      .label = "先に返済: " + status.domain +
                                               " に未処理の整理提案 " + std::to_string(open) +
                                               " 件",
                                      .detail = list_proposals(status.open_proposals)});
        }
    }
    const ConsistencySummary summary = summarize_consistency(statuses);
    if (summary.mismatched == 0 && summary.open_proposals == 0) {
        draft.evidence.push_back(
            {.source = "anatomia",
             .label = "触るドメイン " + std::to_string(summary.total) + " 件は二層整合・返済なし",
             .detail = names});
    }
    return make_axis_result(std::move(draft));
}

std::vector<LayerStatus> layer_statuses(const ProjectFacts& facts,
                                        std::span<const DomainTarget> targets) {
    std::unordered_map<std::string, const clients::BusinessDomain*> business_by_name;
    for (const clients::BusinessDomain& domain : facts.business_domains)
        business_by_name[normalize_name(domain.name)] = &domain;
    std::unordered_map<std::string, const clients::ProgramDomain*> program_by_id;
    for (const clients::ProgramDomain& domain : facts.program_view.domains)
        program_by_id[normalize_name(domain.id)] = &domain;
    ProposalsByDomain proposals = group_proposals(facts);

    std::vector<LayerStatus> statuses;
    for (const DomainTarget& target : targets) {
        const std::string key = normalize_name(target.name());
        const auto business = business_by_name.find(key);
        const auto program = program_by_id.find(key);
        LayerStatus status{.domain = target.name(),
                           .in_business = business != business_by_name.end(),
                           .in_program = program != program_by_id.end(),
                           .open_proposals = proposals[key]};
        if (status.in_program) status.misfit_count = program->second->misfit_count;
        // 別のドメインへの参照は、この組がそろっている証拠にならない
        status.is_linked = status.in_business && status.in_program &&
                           (names_domain(business->second->program_domains, program->second->id) ||
                            names_domain(program->second->business_domains, business->second->id));
        if (target.matched && !facts.implementors.of(*target.matched).empty())
            status.in_program = true;
        statuses.push_back(std::move(status));
    }
    return statuses;
}

DomainOutcome evaluate_domain(const Context& context, const ProjectFacts& facts,
                              const TargetResolution& resolution) {
    const std::vector<LayerStatus> statuses = layer_statuses(facts, resolution.targets);
    MissingList missing = resolution.missing;
    append(missing,
           missing_for(
               facts, {"anatomia_domains_unavailable", "anatomia_domain_view_unavailable",
                       "anatomia_graph_unavailable", "anatomia_entrypoint_graph_unavailable",
                       "anatomia_hotspots_unavailable", "anatomia_business_domain_view_unavailable",
                       "anatomia_program_domain_view_unavailable"}));
    DomainOutcome outcome{.axis = score_domain(statuses, std::move(missing)),
                          .degrade = std::nullopt};
    if (context.initiative.kind == initiative::Kind::Improvement)
        outcome.degrade = assess_degrade(context, facts, resolution.targets, statuses);
    return outcome;
}

} // namespace thaleia::evaluators
