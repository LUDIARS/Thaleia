// Domain: llm-assist
#include "llm/claude.h"

#include <lapilli/test/check.hpp>

#include <atomic>
#include <memory>
#include <string>

using namespace thaleia;

LAPILLI_TEST("答えの中の JSON を取り出す") {
    const auto read = [](const char* answer) { return llm::extract_json(answer)->dump(); };
    LAPILLI_CHECK_EQ(read(R"({"a":1})"), std::string(R"({"a":1})"));
    LAPILLI_CHECK_EQ(read("はい。\n```json\n{\"a\": [1, 2]}\n```\n{\"b\":1}"),
                     std::string(R"({"a":[1,2]})"));
    LAPILLI_CHECK_EQ(read("```\n[1]\n```"), std::string("[1]"));
    LAPILLI_CHECK_EQ(read("答えは [1, 2] です"), std::string("[1,2]"));
    LAPILLI_CHECK_EQ(read("``` 閉じない {\"a\":1}"), std::string(R"({"a":1})"));
}

LAPILLI_TEST("JSON の無い答えは、別の答えにすり替えずに失敗にする") {
    for (const char* answer : {"", "ありません", "{", "}{", "{\"a\":}", "```json\n```"}) {
        const auto read = llm::extract_json(answer);
        LAPILLI_CHECK(!read.has_value());
        LAPILLI_CHECK_EQ(read.error().name, std::string("LlmError"));
    }
}

LAPILLI_TEST("claude が見つからなければ失敗になる") {
    const auto cancel = std::make_shared<std::atomic<bool>>(false);
    const llm::Ask ask = llm::ask_claude({.command = "thaleia-no-such-claude"}, cancel);
    LAPILLI_CHECK_EQ(ask("こんにちは").error().name, std::string("LlmError"));
}
