// Domain: native-foundation
#pragma once
// support の型の条件
#include <concepts>
#include <string>
#include <type_traits>

namespace thaleia::support {

// 失敗の種類。評価の欠損の理由に出るので、Node 版の Error#name と同じ名前にする。
// 相手の返事や手元のパスが混ざらないよう、文は持たない
struct Failure {
    std::string name;
};

// Expected に入れられる値。参照と void は持てない。失敗と見分けがつかない Failure も断る
template <class T>
concept ExpectedValue =
    std::is_object_v<T> && std::move_constructible<T> && !std::same_as<T, Failure>;

} // namespace thaleia::support
