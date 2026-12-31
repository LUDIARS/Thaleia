// Domain: llm-assist
#pragma once
// LLM は、契約でログイン済みの claude コマンドだけを使う (API の鍵は使わない)。
// 1 つの問いに 1 回だけ起こし、失敗を別の答えにすり替えない
#include "support/cancel_flag.h"
#include "support/expected.h"

#include <portus/json.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <string_view>

namespace thaleia::llm {

// 問いを渡して答えの文を受け取る。テストでは差し替える
using Ask = std::function<support::Expected<std::string>(const std::string& prompt)>;

struct ClaudeCommand {
    std::string command = "claude";
    std::string model = "sonnet"; // 役の名前は、起こす直前に Concordia の対応表で決まる
    std::chrono::milliseconds timeout{120'000};
};
[[nodiscard]] Ask ask_claude(ClaudeCommand command, support::CancelFlag cancel);

// 答えの中の最初の JSON ({…} か […])。``` で囲んであれば、その中を見る
[[nodiscard]] support::Expected<portus::Json> extract_json(std::string_view answer);

// 問いを渡して、答えの JSON を受け取る
[[nodiscard]] support::Expected<portus::Json> ask_json(const Ask& ask, const std::string& prompt);

} // namespace thaleia::llm
