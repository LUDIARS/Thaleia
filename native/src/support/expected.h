// Domain: native-foundation
#pragma once
// 失敗を値で返す型 (AIFormat RULE_CODE_CPP §C5.1)。C++23 の std::expected の一部だけを持つ
//   clang 18 + libstdc++ 13 に std::expected が無いので、§C1.7 の条件を満たすまで使う
#include "support/concepts.h"

#include <string_view>
#include <utility>
#include <variant>

namespace thaleia::support {

class Unexpected {
public:
    explicit Unexpected(Failure failure) : failure_(std::move(failure)) {}
    [[nodiscard]] const Failure& error() const& noexcept { return failure_; }
    [[nodiscard]] Failure&& error() && noexcept { return std::move(failure_); }

private:
    Failure failure_;
};

[[nodiscard]] inline Unexpected failure(std::string_view name) {
    return Unexpected(Failure{.name = std::string(name)});
}

template <ExpectedValue T>
class [[nodiscard]] Expected {
public:
    Expected(T value) : state_(std::in_place_index<0>, std::move(value)) {}
    Expected(Unexpected error) : state_(std::in_place_index<1>, std::move(error).error()) {}

    [[nodiscard]] bool has_value() const noexcept { return state_.index() == 0; }
    [[nodiscard]] explicit operator bool() const noexcept { return has_value(); }

    // 値が無いときに読むと std::bad_variant_access。先に has_value() を見る
    [[nodiscard]] const T& value() const& { return std::get<0>(state_); }
    [[nodiscard]] T&& value() && { return std::get<0>(std::move(state_)); }
    [[nodiscard]] const T& operator*() const& { return std::get<0>(state_); }
    [[nodiscard]] T&& operator*() && { return std::get<0>(std::move(state_)); }
    [[nodiscard]] const T* operator->() const { return &std::get<0>(state_); }
    [[nodiscard]] const Failure& error() const& { return std::get<1>(state_); }

private:
    std::variant<T, Failure> state_;
};

} // namespace thaleia::support
