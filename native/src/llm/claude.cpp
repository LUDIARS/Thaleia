// Domain: llm-assist
#include "llm/claude.h"

#include <lapilli/one_shot.hpp>

#include <portus/text.hpp>

#include <cstddef>
#include <utility>

namespace thaleia::llm {
namespace {

using support::Expected;

constexpr const char* kLlmFailure = "LlmError";

// ```json … ``` の中。囲みが無ければ全体
std::string_view inside_fence(std::string_view text) {
    constexpr std::string_view kFence = "```";
    constexpr std::string_view kLanguage = "json";
    const std::size_t open = text.find(kFence);
    if (open == std::string_view::npos) return text;
    std::string_view body = text.substr(open + kFence.size());
    if (body.starts_with(kLanguage)) body.remove_prefix(kLanguage.size());
    const std::size_t close = body.find(kFence);
    return close == std::string_view::npos ? text : body.substr(0, close);
}

} // namespace

Ask ask_claude(ClaudeCommand command, support::CancelFlag cancel) {
    return [command = std::move(command),
            cancel = std::move(cancel)](const std::string& prompt) -> Expected<std::string> {
        try {
            lapilli::one_shot::PrepareOptions prepare;
            prepare.policy = lapilli::one_shot::Policy::allow_node_entry;
            const lapilli::one_shot::Launch launch = lapilli::one_shot::prepare(
                command.command, {"-p", "--model", command.model}, prepare);
            lapilli::one_shot::RunOptions run;
            run.timeout = command.timeout;
            const lapilli::process::Result result =
                lapilli::one_shot::run(launch, prompt, run, cancel.get());
            if (!result.ok()) return support::failure(kLlmFailure);
            return portus::utf8_decode_lossy(result.out, false);
        } catch (const lapilli::one_shot::OneShotError&) { // 見つからない、役の名前が解けない
            return support::failure(kLlmFailure);
        }
    };
}

Expected<portus::Json> extract_json(std::string_view answer) {
    constexpr std::size_t kMaxDepth = 512;
    const std::string_view body = inside_fence(answer);
    const std::size_t start = body.find_first_of("[{");
    if (start == std::string_view::npos) return support::failure(kLlmFailure);
    const std::size_t end = body.rfind(body[start] == '{' ? '}' : ']');
    if (end == std::string_view::npos || end <= start) return support::failure(kLlmFailure);
    try {
        return portus::Json::parse(body.substr(start, end + 1 - start), kMaxDepth);
    } catch (const portus::JsonError&) {
        return support::failure(kLlmFailure);
    }
}

Expected<portus::Json> ask_json(const Ask& ask, const std::string& prompt) {
    const Expected<std::string> answer = ask(prompt);
    if (!answer) return support::Unexpected(answer.error());
    return extract_json(*answer);
}

} // namespace thaleia::llm
