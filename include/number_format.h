#ifndef NUMBER_FORMAT_H
#define NUMBER_FORMAT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NUMBER_FORMAT_OUT_OF_RANGE_TEXT "Out of range"

// a '\0' thousands separator means no grouping.
void format_grouped_number(long double value, int decimal_places, char thousands_separator,
    int decimal_comma, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif
