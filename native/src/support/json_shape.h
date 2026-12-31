// Domain: native-foundation
#pragma once
// 外から来た JSON を、Node 版と同じ緩さで読む。
// 項目が無いのは許し、Node 版なら TypeError になる形 (null の中を読む、配列でない物を回す) だけを
// 失敗として覚える。読み終えてから is_broken() を見る
#include <portus/json.hpp>

#include <string>
#include <string_view>

namespace thaleia::support {

class ShapeReader {
public:
    // value.key。無い項目は null
    const portus::Json& member(const portus::Json& value, std::string_view key);
    // value ?? [] を回すときの中身
    const portus::Json::Array& items(const portus::Json& value);
    [[nodiscard]] bool is_broken() const { return is_broken_; }

private:
    bool is_broken_ = false;
};

// String(value ?? fallback)
[[nodiscard]] std::string text_or(const portus::Json& value, std::string_view fallback = {});
// Number(value ?? 0)
[[nodiscard]] double number_or_zero(const portus::Json& value);
// first ?? second
[[nodiscard]] const portus::Json& first_present(const portus::Json& first,
                                                const portus::Json& second);

} // namespace thaleia::support
