// Domain: native-foundation
#include "support/number.h"

#include <lapilli/js_math.hpp>
#include <lapilli/json.hpp>

namespace thaleia::support {

using lapilli::js_math::js_round;

double round_to_tenth(double value) { return js_round(value * 10) / 10; }
double round_to_thousandth(double value) { return js_round(value * 1000) / 1000; }
std::string number_text(double value) { return lapilli::json::number_to_js_string(value); }
std::string rounded_text(double value) { return number_text(js_round(value)); }
std::string fixed_text(double value, int digits) {
    return lapilli::js_math::js_to_fixed(value, digits);
}

} // namespace thaleia::support
