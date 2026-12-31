// Domain: native-foundation
#pragma once
// JavaScript と同じ数の丸めと書き方
#include <string>

namespace thaleia::support {

[[nodiscard]] double round_to_tenth(double value);              // Math.round(value * 10) / 10
[[nodiscard]] double round_to_thousandth(double value);         // Math.round(value * 1000) / 1000
[[nodiscard]] std::string number_text(double value);            // String(value)。NaN は "NaN"
[[nodiscard]] std::string rounded_text(double value);           // String(Math.round(value))
[[nodiscard]] std::string fixed_text(double value, int digits); // value.toFixed(digits)

} // namespace thaleia::support
