// Domain: discussion-matrix
#pragma once
// 議論の軸。Discutere のペルソナの発話を LLM で 2 軸 (実現性、体験価値)
// に写し、内部スコアと合否を出す。 議論が無ければ起票する
#include "evaluators/context.h"
#include "initiative/types.h"

#include <optional>
#include <string>

namespace thaleia::evaluators {

struct DiscussionOutcome {
    initiative::AxisResult axis;
    std::optional<initiative::DiscussionDetail> detail; // 議論が取れなければ nullopt
    bool is_fully_mapped = false;                       // 全員の方向が分かり、過半の判定に使える
};
[[nodiscard]] DiscussionOutcome evaluate_discussion(
    const Context& context, const std::optional<std::string>& intended_affect);

} // namespace thaleia::evaluators
