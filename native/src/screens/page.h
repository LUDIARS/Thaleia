// Domain: ux-surface
#pragma once
// 画面の枠と、どの画面でも使う部品。保存した JSON
// は手で直されうるので、どの形でも崩れないように読む
#include <portus/json.hpp>
#include <portus/markup.hpp>

#include <string>
#include <string_view>

namespace thaleia::screens {

struct FrameView {
    std::string_view title;
    std::string_view heading;
    std::string_view lead;  // 見出しの下の説明。空なら出さない
    std::string_view style; // CSS のアドレス
    bool has_script = false;
};
[[nodiscard]] portus::markup::Html page(const FrameView& frame, const portus::markup::Html& main);
// 一覧と詳細の枠
[[nodiscard]] portus::markup::Html initiative_page(const portus::markup::Html& main);

[[nodiscard]] std::string shown_text(const portus::Json& value);  // 無ければ空
[[nodiscard]] double shown_number(const portus::Json& value);     // 数でなければ 0
[[nodiscard]] std::string shown_tenth(const portus::Json& value); // 小数 1 桁まで
[[nodiscard]] std::string shown_tenth(double value);
[[nodiscard]] std::string shown_percent(const portus::Json& value); // 0〜1 を % で

[[nodiscard]] std::string axis_label(const portus::Json& axis);
[[nodiscard]] portus::markup::Html verdict_tag(const portus::Json& verdict);

} // namespace thaleia::screens
