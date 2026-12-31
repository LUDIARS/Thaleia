// Domain: native-foundation
#include "support/collation.h"

#include <portus/web/text/utf8.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace thaleia::support {
namespace {

// 記号と空白。この並びが、そのまま順番になる (数字と英字はこの後)
constexpr std::u32string_view kSymbols =
    U"\t\n\v\f\r _-–—〜・,、;:!?.…。'\"()[]{}〈〉《》「」『』【】〔〕§@*/\\&#%※`^°←→↑↓⇒+±÷×<=>|~"
    U"■□▲△▼▽◆◇○◎●★☆♪々ー$";

constexpr std::uint32_t kDigitBase = 0x1000;
constexpr std::uint32_t kLatinBase = 0x2000;
constexpr std::uint32_t kKanaBase = 0x3000;
constexpr std::uint32_t kOtherBase = 0x100000;
constexpr std::uint32_t kHanBase = 0x400000;

// 同じ文字の書き分けの順
enum class Form : std::uint8_t {
    Plain,
    Wide,
    Upper,
    WideUpper,
    SmallKatakana,
    HalfSmallKatakana,
    Katakana,
    HalfKatakana
};

struct Weight {
    std::uint32_t primary = 0;
    std::uint8_t mark = 0; // 1 は濁点、2 は半濁点
    Form form = Form::Plain;
};

struct Kana {
    char32_t base = 0; // 大きい、濁点の無いひらがな
    std::uint8_t mark = 0;
    bool is_small = false;
};

Kana split_kana(char32_t hiragana) {
    constexpr std::u32string_view kSmall = U"ぁぃぅぇぉっゃゅょゎゕゖ";
    constexpr std::u32string_view kLarge = U"あいうえおつやゆよわかけ";
    if (const std::size_t at = kSmall.find(hiragana); at != std::u32string_view::npos)
        return {.base = kLarge[at], .mark = 0, .is_small = true};
    constexpr std::u32string_view kVoiced = U"がぎぐげござじずぜぞだぢづでどばびぶべぼゔ";
    constexpr std::u32string_view kUnvoiced = U"かきくけこさしすせそたちつてとはひふへほう";
    if (const std::size_t at = kVoiced.find(hiragana); at != std::u32string_view::npos)
        return {.base = kUnvoiced[at], .mark = 1, .is_small = false};
    constexpr std::u32string_view kHalfVoiced = U"ぱぴぷぺぽ";
    constexpr std::u32string_view kHalfBase = U"はひふへほ";
    if (const std::size_t at = kHalfVoiced.find(hiragana); at != std::u32string_view::npos)
        return {.base = kHalfBase[at], .mark = 2, .is_small = false};
    return {.base = hiragana, .mark = 0, .is_small = false};
}

std::optional<Weight> kana_weight(char32_t c) {
    constexpr char32_t kKatakanaShift = 0x60;
    const bool is_katakana = c >= U'ァ' && c <= U'ヶ';
    if (!is_katakana && (c < U'ぁ' || c > U'ゖ')) return std::nullopt;
    const Kana kana = split_kana(is_katakana ? c - kKatakanaShift : c);
    Form form = kana.is_small ? Form::Plain : Form::Wide;
    if (is_katakana) form = kana.is_small ? Form::SmallKatakana : Form::Katakana;
    return Weight{.primary = kKanaBase + static_cast<std::uint32_t>(kana.base - U'ぁ'),
                  .mark = kana.mark,
                  .form = form};
}

// 引用符は、形が違っても同じ重さになる
struct Quote {
    char32_t base = 0;
    std::uint8_t mark = 0;
};
Quote plain_quote(char32_t c) {
    switch (c) {
        case U'‘': return {.base = U'\'', .mark = 1};
        case U'’': return {.base = U'\'', .mark = 2};
        case U'“': return {.base = U'"', .mark = 1};
        case U'”': return {.base = U'"', .mark = 2};
        default: return {.base = c, .mark = 0};
    }
}

Weight weight_of(char32_t c) {
    constexpr char32_t kWideFirst = 0xFF01;
    constexpr char32_t kWideLast = 0xFF5E;
    constexpr char32_t kWideShift = 0xFEE0;
    constexpr char32_t kWideSpace = 0x3000;
    const bool is_wide = (c >= kWideFirst && c <= kWideLast) || c == kWideSpace;
    if (is_wide) c = c == kWideSpace ? U' ' : c - kWideShift;
    const Form plain = is_wide ? Form::Wide : Form::Plain;
    if (c >= U'0' && c <= U'9')
        return {.primary = kDigitBase + static_cast<std::uint32_t>(c - U'0'), .form = plain};
    if (c >= U'a' && c <= U'z')
        return {.primary = kLatinBase + static_cast<std::uint32_t>(c - U'a'), .form = plain};
    if (c >= U'A' && c <= U'Z')
        return {.primary = kLatinBase + static_cast<std::uint32_t>(c - U'A'),
                .form = is_wide ? Form::WideUpper : Form::Upper};
    const Quote quote = plain_quote(c);
    if (const std::size_t at = kSymbols.find(quote.base); at != std::u32string_view::npos)
        return {.primary = static_cast<std::uint32_t>(at) + 1, .mark = quote.mark, .form = plain};
    if (const std::optional<Weight> kana = kana_weight(c)) return *kana;
    constexpr char32_t kHanFirst = 0x4E00;
    constexpr char32_t kHanLast = 0x9FFF;
    return {.primary = (c >= kHanFirst && c <= kHanLast ? kHanBase : kOtherBase) +
                       static_cast<std::uint32_t>(c)};
}

// 半角のカタカナと句読点。全角の同じ文字の、すぐ後に並ぶ
std::optional<Weight> half_width_weight(char32_t c) {
    constexpr char32_t kFirst = 0xFF61;
    constexpr std::u32string_view kFullWidth =
        U"。「」、・ヲァィゥェォャュョッーアイウエオカキクケコサシスセソタチツテトナニヌネノ"
        U"ハヒフヘホマミムメモヤユヨラリルレロワン";
    if (c < kFirst || c - kFirst >= kFullWidth.size()) return std::nullopt;
    Weight weight = weight_of(kFullWidth[c - kFirst]);
    if (weight.form == Form::SmallKatakana) weight.form = Form::HalfSmallKatakana;
    if (weight.form == Form::Katakana) weight.form = Form::HalfKatakana;
    if (weight.form == Form::Plain) weight.form = Form::Wide;
    return weight;
}

std::vector<Weight> weights_of(std::string_view text) {
    constexpr char32_t kHalfVoiced = 0xFF9E; // 次が半濁点。前の文字に付く
    std::vector<Weight> weights;
    for (std::size_t at = 0; at < text.size();) {
        const portus::web::js::DecodedChar next = portus::web::js::char_at(text, at);
        const char32_t c = next.code_point;
        at += std::max<std::size_t>(next.bytes, 1);
        if ((c == kHalfVoiced || c == kHalfVoiced + 1) && !weights.empty()) {
            weights.back().mark = static_cast<std::uint8_t>(c - kHalfVoiced + 1);
        } else {
            const std::optional<Weight> half = half_width_weight(c);
            weights.push_back(half ? *half : weight_of(c));
        }
    }
    return weights;
}

template <class Part>
    requires std::regular_invocable<Part, const Weight&>
std::weak_ordering compare_by(const std::vector<Weight>& a, const std::vector<Weight>& b,
                              Part part) {
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
        if (const auto order = part(a[i]) <=> part(b[i]); order != 0) return order;
    return a.size() <=> b.size();
}

} // namespace

std::weak_ordering compare_names(std::string_view a, std::string_view b) {
    if (a == b) return std::weak_ordering::equivalent;
    const std::vector<Weight> left = weights_of(a);
    const std::vector<Weight> right = weights_of(b);
    const auto primary = compare_by(left, right, [](const Weight& w) { return w.primary; });
    if (primary != 0) return primary;
    const auto mark = compare_by(left, right, [](const Weight& w) { return w.mark; });
    if (mark != 0) return mark;
    return compare_by(left, right, [](const Weight& w) { return w.form; });
}

} // namespace thaleia::support
