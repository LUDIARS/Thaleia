// Domain: evaluation
#include "evaluators/cost.h"

#include "evaluators/axis.h"
#include "support/number.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace thaleia::evaluators {
namespace {

DomainSurface surface_of(const ProjectFacts& facts, const std::string& domain) {
    const DomainSize size = domain_size(facts, domain);
    return {.domain = domain,
            .files = size.files,
            .functions = size.functions,
            .fan_in = domain_fan_in(facts, domain)};
}

} // namespace

double surface_size(const DomainSurface& surface) {
    constexpr double kFileWeight = 2; // ファイルは触る単位なので、関数より重く数える
    return static_cast<double>(surface.functions) +
           (static_cast<double>(surface.files) * kFileWeight) + static_cast<double>(surface.fan_in);
}

SurfaceTotal summarize_surface(std::span<const DomainSurface> surfaces, double median) {
    constexpr double kNewDomainFactor = 1.5;
    SurfaceTotal total;
    for (const DomainSurface& surface : surfaces) {
        if (surface.is_new) {
            ++total.new_domains;
            total.from_new += std::max(1.0, median) * kNewDomainFactor;
        } else {
            total.existing += surface_size(surface);
        }
    }
    return total;
}

double surface_to_score(double total) {
    constexpr double kCeiling = 3000;
    constexpr double kFull = 100;
    if (!std::isfinite(total) || total <= 0) return kFull;
    const double ratio = std::log10(1 + total) / std::log10(1 + kCeiling);
    return std::max(0.0, kFull * (1 - ratio));
}

initiative::AxisResult score_cost(std::span<const DomainSurface> surfaces, double median,
                                  initiative::MissingList missing) {
    constexpr std::size_t kSignals = 2; // ドメインの特定、Anatomia の面積
    AxisDraft draft{.axis = initiative::Axis::Cost,
                    .score = kNeutralScore,
                    .signals = kSignals,
                    .evidence = {},
                    .missing = std::move(missing)};
    if (surfaces.empty()) {
        draft.missing.push_back(
            {.code = "cost_no_target_domain",
             .reason = "企画本文から触るドメインを特定できなかったため面積を出せない"});
        return make_axis_result(std::move(draft));
    }
    const SurfaceTotal total = summarize_surface(surfaces, median);
    draft.score = surface_to_score(total.total());
    draft.evidence.push_back({.source = "anatomia",
                              .label = "変更面積 " + support::rounded_text(total.total()) +
                                       " (既存 " + support::rounded_text(total.existing) +
                                       " + 新規 " + support::rounded_text(total.from_new) + ")",
                              .detail = "触るドメイン " + std::to_string(surfaces.size()) +
                                        " 件 (うち新規 " + std::to_string(total.new_domains) +
                                        " 件)"});
    for (const DomainSurface& surface : surfaces) {
        draft.evidence.push_back({.source = "anatomia",
                                  .label = surface.domain + (surface.is_new ? " (新規)" : ""),
                                  .detail = "ファイル " + std::to_string(surface.files) +
                                            " / 関数 " + std::to_string(surface.functions) +
                                            " / fan-in " + std::to_string(surface.fan_in)});
    }
    return make_axis_result(std::move(draft));
}

double median_surface(const ProjectFacts& facts) {
    std::vector<double> sizes;
    for (const std::string& domain : facts.domains) {
        const double size = surface_size(surface_of(facts, domain));
        if (size > 0) sizes.push_back(size);
    }
    if (sizes.empty()) return 0;
    std::ranges::sort(sizes);
    const std::size_t middle = sizes.size() / 2;
    return sizes.size() % 2 == 1 ? sizes[middle] : (sizes[middle - 1] + sizes[middle]) / 2;
}

initiative::AxisResult evaluate_cost(const ProjectFacts& facts,
                                     const TargetResolution& resolution) {
    std::vector<DomainSurface> surfaces;
    for (const DomainTarget& target : resolution.targets) {
        surfaces.push_back(target.matched ? surface_of(facts, *target.matched)
                                          : DomainSurface{.domain = target.raw, .is_new = true});
    }
    initiative::MissingList missing = resolution.missing;
    append(missing,
           missing_for(facts,
                       {"anatomia_domains_unavailable", "anatomia_domain_view_unavailable",
                        "anatomia_graph_unavailable", "anatomia_entrypoint_graph_unavailable"}));
    return score_cost(surfaces, median_surface(facts), std::move(missing));
}

} // namespace thaleia::evaluators
