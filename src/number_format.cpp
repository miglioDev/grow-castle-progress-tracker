#include "number_format.h"

#include <cmath>
#include <cstdio>
#include <string>

extern "C" void format_grouped_number(long double value, int decimal_places, char thousands_separator,
    int decimal_comma, char *out, size_t out_size)
{
    if (!out || out_size == 0) {
        return;
    }
    if (!std::isfinite(value)) {
        std::snprintf(out, out_size, "%s", NUMBER_FORMAT_OUT_OF_RANGE_TEXT);
        return;
    }
    if (decimal_places < 0) {
        decimal_places = 0;
    }
    char raw[128];
    // needs the c99 printf enabled in cmake.
    std::snprintf(raw, sizeof(raw), "%.*Lf", decimal_places, value);

    std::string formatted(raw);
    const size_t decimal = formatted.find('.');
    const size_t integer_end = decimal == std::string::npos ? formatted.size() : decimal;
    // set the decimal mark first, so grouping dots are not mistaken for it.
    if (decimal_comma && decimal != std::string::npos) {
        formatted[decimal] = ',';
    }
    const size_t sign_offset = !formatted.empty() && (formatted[0] == '-' || formatted[0] == '+') ? 1 : 0;
    if (thousands_separator != '\0') {
        for (size_t position = integer_end; position > sign_offset + 3; position -= 3) {
            formatted.insert(position - 3, 1, thousands_separator);
        }
    }
    std::snprintf(out, out_size, "%s", formatted.c_str());
}
