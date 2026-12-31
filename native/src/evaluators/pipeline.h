// Domain: evaluation
#pragma once
// 評価 1 回。5 つの軸と種別ごとの決まりを動かし、判定までまとめる
//   UX の軸が出す「意図された体験」を議論の起票に、触るドメインをコストとドメインの軸に使うので、
//   この 2 つを先に済ませる。ほかは並べて動かす
#include "evaluators/context.h"
#include "initiative/types.h"

#include <string>

namespace thaleia::evaluators {

[[nodiscard]] initiative::Evaluation evaluate(const Context& context, std::string initiative_id,
                                              std::string now);

} // namespace thaleia::evaluators
