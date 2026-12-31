// Domain: native-foundation
#pragma once
// 一覧を上限で切る。上限は問い合わせの数字のままで、小数もありうる (slice(0, max)
// と同じく切り捨てる)
#include <cstddef>

namespace thaleia::support {

[[nodiscard]] constexpr bool is_cut(std::size_t size, double max) {
    return static_cast<double>(size) > max;
}
// max は 0 以上
[[nodiscard]] constexpr std::size_t taken(std::size_t size, double max) {
    return is_cut(size, max) ? static_cast<std::size_t>(max) : size;
}

} // namespace thaleia::support
