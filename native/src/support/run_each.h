// Domain: native-foundation
#pragma once
// 0〜count-1 の仕事を、決めた数のスレッドで分けて動かし、答えを番号の順に返す
#include <algorithm>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <future>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace thaleia::support {

template <std::invocable<std::size_t> Work>
[[nodiscard]] auto run_each(std::size_t count, std::size_t max_threads, const Work& work) {
    using Answer = std::invoke_result_t<const Work&, std::size_t>;
    std::vector<std::optional<Answer>> answers(count);
    std::atomic<std::size_t> next = 0;
    const auto take_turns = [&] {
        for (std::size_t index = next++; index < count; index = next++)
            answers[index].emplace(work(index));
    };
    std::vector<std::future<void>> running;
    for (std::size_t i = 0; i < std::min(count, max_threads); ++i)
        running.push_back(std::async(std::launch::async, take_turns));
    for (std::future<void>& each : running) each.get();
    std::vector<Answer> ordered;
    ordered.reserve(count);
    for (std::optional<Answer>& answer : answers) ordered.push_back(*std::move(answer));
    return ordered;
}

} // namespace thaleia::support
