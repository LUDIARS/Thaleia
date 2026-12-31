// Domain: native-foundation
#include "support/json_shape.h"

#include <portus/web/text/coerce.hpp>

namespace thaleia::support {

using portus::Json;

const Json& ShapeReader::member(const Json& value, std::string_view key) {
    if (value.is_null()) is_broken_ = true;
    return value.at(key);
}

const Json::Array& ShapeReader::items(const Json& value) {
    if (!value.is_null() && !value.is_array()) is_broken_ = true;
    return value.items();
}

std::string text_or(const Json& value, std::string_view fallback) {
    return value.is_null() ? std::string(fallback) : portus::web::js::to_string(value);
}

double number_or_zero(const Json& value) {
    return value.is_null() ? 0 : portus::web::js::to_number(value);
}

const Json& first_present(const Json& first, const Json& second) {
    return first.is_null() ? second : first;
}

} // namespace thaleia::support
