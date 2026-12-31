// Domain: native-foundation
#pragma once
// いくつかの仕事を並べて動かし、全部の答えを待つ (Node 版の Promise.all)
#include <concepts>
#include <future>
#include <tuple>
#include <type_traits>
#include <utility>

namespace thaleia::support {

// 参照で受けた物は、答えがそろうまで生きていること
template <std::invocable... Works>
[[nodiscard]] auto run_together(Works... works) {
    std::tuple<std::future<std::invoke_result_t<Works>>...> running{
        std::async(std::launch::async, std::move(works))...};
    return std::apply([](auto&... each) { return std::tuple(each.get()...); }, running);
}

} // namespace thaleia::support
