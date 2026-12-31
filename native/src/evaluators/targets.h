// Domain: evaluation
#pragma once
// 施策が触るドメイン。候補は LLM が本文から挙げ、Anatomia
// の検出ドメインへは名前で決まった通りに寄せる
#include "clients/augur.h"
#include "initiative/types.h"
#include "llm/claude.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace thaleia::evaluators {

struct DomainTarget {
    std::string raw;                    // LLM が挙げた名前
    std::optional<std::string> matched; // 検出ドメインの名前。無ければ新しく作るドメイン
    [[nodiscard]] const std::string& name() const { return matched ? *matched : raw; }
};
using TargetList = std::vector<DomainTarget>;

struct TargetResolution {
    TargetList targets;
    initiative::MissingList missing;
};

[[nodiscard]] TargetResolution resolve_targets(const llm::Ask& ask,
                                               const initiative::InitiativeInput& initiative,
                                               std::span<const std::string> known_domains);

// 触るドメインに登録された、動いているテストの数
[[nodiscard]] double count_active_tests(std::span<const clients::AugurTest> tests,
                                        std::span<const DomainTarget> targets);
// ドメイン 1 つに 2 件あれば足りるとみなした、0〜1 の割合
[[nodiscard]] double test_coverage(double active_tests, std::span<const DomainTarget> targets);

// 問いに入れる施策の本文 (長ければ切る)
[[nodiscard]] std::string initiative_for_prompt(const initiative::InitiativeInput& initiative,
                                                std::size_t max_body);

} // namespace thaleia::evaluators
