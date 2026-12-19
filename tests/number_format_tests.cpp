// keep this include order: it is the one that broke long double printing.
#include <stdio.h>
#include <string.h>

#include "number_format.h"

#include <cassert>
#include <cmath>
#include <string>

static std::string format(long double value, int decimals, char separator, int decimal_comma)
{
    char out[128] = {};
    format_grouped_number(value, decimals, separator, decimal_comma, out, sizeof(out));
    return out;
}

static void testLongDoubleIsPrinted()
{
    assert(format(1234.5L, 2, ',', 0) == "1,234.50");
    assert(format(508.8019777L, 2, ',', 0) == "508.80");
    char direct[64] = {};
    snprintf(direct, sizeof(direct), "%.2Lf", 1234.5L);
    assert(strcmp(direct, "1234.50") == 0);
}

static void testSeparators()
{
    assert(format(1234567.891L, 2, ',', 0) == "1,234,567.89");
    assert(format(1234567.891L, 2, '.', 1) == "1.234.567,89");
    assert(format(1234567.891L, 2, ' ', 0) == "1 234 567.89");
    assert(format(1234567.891L, 0, '\0', 0) == "1234568");
    assert(format(-1234.5L, 1, ',', 0) == "-1,234.5");
    assert(format(999.0L, 2, ',', 0) == "999.00");
    assert(format(0.0L, 2, ',', 0) == "0.00");
}

static void testGoldKeepsAllDigits()
{
    if (sizeof(long double) <= sizeof(double)) {
        return;   // msvc: long double is double
    }
    assert(format(999999975403440500.0L, 0, ',', 0) == "999,999,975,403,440,500");
}

static void testOutOfRange()
{
    assert(format(INFINITY, 2, ',', 0) == NUMBER_FORMAT_OUT_OF_RANGE_TEXT);
    assert(format(NAN, 2, ',', 0) == NUMBER_FORMAT_OUT_OF_RANGE_TEXT);
}

int main()
{
    testLongDoubleIsPrinted();
    testSeparators();
    testGoldKeepsAllDigits();
    testOutOfRange();
    printf("number_format_tests: all checks passed\n");
    return 0;
}
