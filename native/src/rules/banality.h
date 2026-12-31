// Domain: risk-rules
#pragma once
// 新規制作の施策の凡庸さ。Ludus の辞書と Discutere のゲームの、既にあるパターンとの語の重なりで測る
//   凡庸度 = いちばん似ているものの類似度 × min(1, 当たった数 / 5)
#include "evaluators/context.h"
#include "initiative/types.h"

#include <span>
#include <string>
#include <string_view>

namespace thaleia::rules {

struct KnownPattern {
    std::string source; // ludus / discutere
    std::string name;
    std::string text; // 照合に使う文 (名前、要約、タグ)
};

// penalty_k は、凡庸度が 1 のときに引く点
[[nodiscard]] initiative::BanalityResult assess_banality(std::string_view text,
                                                         std::span<const KnownPattern> patterns,
                                                         double penalty_k,
                                                         initiative::MissingList missing);

[[nodiscard]] initiative::BanalityResult evaluate_banality(const evaluators::Context& context);

} // namespace thaleia::rules
