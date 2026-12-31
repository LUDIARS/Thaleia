// Domain: ux-surface
#pragma once
// 実行ファイルに含めた web/ のファイル。定義は thaleia_embed_text (CMake) が作る
#include <string_view>

namespace thaleia::screens {

extern const std::string_view style_css;
extern const std::string_view unified_css;
extern const std::string_view app_js;

} // namespace thaleia::screens
