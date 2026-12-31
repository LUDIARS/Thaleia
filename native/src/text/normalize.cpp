// Domain: evaluation
#include "text/normalize.h"

#include <portus/web/text/lower_case.hpp>
#include <portus/web/text/nfkc.hpp>
#include <portus/web/text/utf8.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>

namespace thaleia::text {
namespace {

namespace js = portus::web::js;

// 重なりが、冠詞や前置詞でかさ上げされるのを防ぐ (日本語の助詞は、もともと語に採らない)
constexpr std::array<std::string_view, 23> kStopWords{
    "the", "a",  "an",   "and",  "or", "of", "to", "in", "on",   "for",    "with",   "is",
    "are", "be", "this", "that", "it", "as", "by", "at", "from", "system", "feature"};

bool is_word_start(char32_t c) { return (c >= U'a' && c <= U'z') || (c >= U'0' && c <= U'9'); }
bool is_word_part(char32_t c) {
    return is_word_start(c) || c == U'_' || c == U'+' || c == U'#' || c == U'-';
}
bool is_han_or_katakana(char32_t c) {
    return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x30A0 && c <= 0x30FF);
}

// starts で始まり continues が続く、2 文字以上の塊を集める
template <std::predicate<char32_t> Starts, std::predicate<char32_t> Continues>
void collect_runs(std::string_view text, Starts starts, Continues continues, TokenSet& tokens) {
    std::size_t begin = 0;
    std::size_t length = 0; // 今の塊の文字数
    const auto finish = [&](std::size_t end) {
        const std::string_view run = text.substr(begin, end - begin);
        if (length >= 2 && !std::ranges::contains(kStopWords, run)) tokens.emplace(run);
        length = 0;
    };
    for (std::size_t at = 0; at < text.size();) {
        const js::DecodedChar next = js::char_at(text, at);
        if (length > 0 && !continues(next.code_point)) finish(at);
        if (length > 0 || starts(next.code_point)) {
            if (length == 0) begin = at;
            ++length;
        }
        at += next.bytes;
    }
    if (length > 0) finish(text.size());
}

} // namespace

std::string normalize_name(std::string_view name) {
    const std::string lower = js::to_lower_case(js::nfkc(name));
    std::string kept;
    for (std::size_t at = 0; at < lower.size();) {
        if (const std::size_t blank = js::whitespace_at(lower, at); blank > 0) {
            at += blank;
            continue;
        }
        const char c = lower[at++];
        if (c != '_' && c != '-' && c != '.' && c != '/') kept += c;
    }
    return kept;
}

TokenSet token_set(std::string_view text) {
    const std::string normalized = js::to_lower_case(js::nfkc(text));
    TokenSet tokens;
    collect_runs(normalized, is_word_start, is_word_part, tokens);
    collect_runs(normalized, is_han_or_katakana, is_han_or_katakana, tokens);
    return tokens;
}

double overlap_coefficient(const TokenSet& a, const TokenSet& b) {
    const TokenSet& smaller = a.size() <= b.size() ? a : b;
    const TokenSet& larger = a.size() <= b.size() ? b : a;
    if (smaller.empty()) return 0;
    const auto hits = std::ranges::count_if(
        smaller, [&](const std::string& token) { return larger.contains(token); });
    return static_cast<double>(hits) / static_cast<double>(smaller.size());
}

} // namespace thaleia::text
