// Domain: risk-rules
#pragma once
// 見送りの決まり。改善の施策の危険度が線以上なら、ほかの軸がどれだけ良くても見送る
#include "initiative/types.h"

#include <optional>
#include <string>
#include <vector>

namespace thaleia::rules {

// 見送る理由。見送らないなら空。危険度があるのは改善の施策だけ
[[nodiscard]] std::vector<std::string> defer_reasons(
    const std::optional<initiative::DegradeRisk>& degrade, double threshold);

} // namespace thaleia::rules
