// Domain: evaluation
#include "evaluators/targets.h"

#include "evaluators/axis.h"
#include "support/expected.h"
#include "text/normalize.h"

#include <portus/text.hpp>
#include <portus/web/text/coerce.hpp>
#include <portus/web/text/text.hpp>

#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace thaleia::evaluators {
namespace {

using support::Expected;
using text::normalize_name;

std::string prompt_for(const initiative::InitiativeInput& initiative,
                       std::span<const std::string> known_domains) {
    constexpr std::size_t kMaxKnown = 200;
    constexpr std::size_t kMaxBody = 20'000;
    const auto known = known_domains.first(std::min(known_domains.size(), kMaxKnown));
    std::string names;
    for (const std::string& name : known) names += (names.empty() ? "" : ", ") + name;
    return "あなたはコードベースのドメイン分割を読むアシスタントです。\n"
           "次の企画を実装するときに触るドメイン名を挙げてください。\n"
           "既知のドメイン名に該当するものはその名前をそのまま使い、\n"
           "該当が無い場合だけ新しい名前を書いてください。\n"
           "\n"
           "# 既知のドメイン (" +
           std::to_string(known.size()) + " 件)\n" + (known.empty() ? "(未取得)" : names) +
           "\n\n# 企画\n" + initiative_for_prompt(initiative, kMaxBody) +
           "\n\n# 出力\n"
           "JSON のみ。 説明文は書かないでください。\n"
           R"({"domains": ["...", "..."]})";
}

} // namespace

std::string initiative_for_prompt(const initiative::InitiativeInput& initiative,
                                  std::size_t max_body) {
    return "タイトル: " + initiative.title +
           "\n種別: " + std::string(initiative::kind_name(initiative.kind)) + "\n" +
           portus::web::js::slice_units(initiative.body, max_body);
}

TargetResolution resolve_targets(const llm::Ask& ask, const initiative::InitiativeInput& initiative,
                                 std::span<const std::string> known_domains) {
    constexpr std::size_t kMaxTargets = 8;
    TargetResolution made;
    const Expected<portus::Json> answer = llm::ask_json(ask, prompt_for(initiative, known_domains));
    if (!answer) {
        made.missing.push_back(missing_from("llm_domain_extraction_failed", answer.error()));
        return made;
    }
    std::vector<std::string> candidates;
    for (const portus::Json& domain : answer->at("domains").items()) {
        std::string name(portus::ecma_trim(portus::web::js::to_string(domain)));
        if (!name.empty()) candidates.push_back(std::move(name));
    }
    if (candidates.size() > kMaxTargets) candidates.resize(kMaxTargets);

    std::unordered_map<std::string, std::string> known;
    for (const std::string& name : known_domains) known[normalize_name(name)] = name;
    std::unordered_set<std::string> seen;
    for (std::string& candidate : candidates) {
        const std::string key = normalize_name(candidate);
        if (key.empty() || !seen.insert(key).second) continue;
        const auto match = known.find(key);
        made.targets.push_back(
            {.raw = std::move(candidate),
             .matched = match == known.end() ? std::nullopt : std::optional(match->second)});
    }
    return made;
}

double count_active_tests(std::span<const clients::AugurTest> tests,
                          std::span<const DomainTarget> targets) {
    std::unordered_set<std::string> names;
    for (const DomainTarget& target : targets) names.insert(normalize_name(target.name()));
    const auto is_relevant = [&](const clients::AugurTest& test) {
        return test.is_active && std::ranges::any_of(test.domains, [&](const std::string& domain) {
                   return names.contains(normalize_name(domain));
               });
    };
    return static_cast<double>(std::ranges::count_if(tests, is_relevant));
}

double test_coverage(double active_tests, std::span<const DomainTarget> targets) {
    constexpr double kTestsPerDomain = 2;
    const double domains = std::max(1.0, static_cast<double>(targets.size()));
    return std::min(1.0, active_tests / (domains * kTestsPerDomain));
}

} // namespace thaleia::evaluators
