#include "chart_scale.h"

#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::fmax(1.0, std::fmax(std::fabs(a), std::fabs(b)));
}

static void testLinearAxisRoundTicks() {
    ChartAxis axis = {};
    assert(chart_linear_axis(6.6, 9.0, 5, &axis) == 1);
    assert(!axis.logarithmic);
    assert(near(axis.step, 1.0));
    assert(axis.minimum <= 6.6 && axis.maximum >= 9.0);
    assert(near(axis.minimum, 6.0) && near(axis.maximum, 10.0));
    assert(axis.decimals == 0);
    assert(chart_linear_axis(8.95, 9.05, 5, &axis) == 1);
    assert(near(axis.step, 0.05));
    assert(axis.decimals == 2);

    assert(chart_linear_axis(0.038, 0.106, 5, &axis) == 1);
    assert(near(axis.step, 0.02));
    assert(axis.decimals == 2);
    assert(axis.minimum >= 0.0 && axis.minimum <= 0.038);
    assert(axis.maximum >= 0.106);

    double ticks[16];
    const int count = chart_axis_ticks(&axis, ticks, 16);
    assert(count >= 3 && count <= 8);
    assert(near(ticks[0], axis.minimum));
    assert(near(ticks[count - 1], axis.maximum));
    for (int index = 1; index < count; ++index) {
        assert(near(ticks[index] - ticks[index - 1], axis.step));
    }
}

static void testLinearAxisEdgeCases() {
    ChartAxis axis = {};
    assert(chart_linear_axis(0.045, 0.045, 5, &axis) == 1);
    assert(axis.minimum < 0.045 && axis.maximum > 0.045);
    assert(chart_linear_axis(0.0, 0.0, 5, &axis) == 1);
    assert(axis.minimum == 0.0 && axis.maximum > 0.0);
    assert(chart_linear_axis(0.001, 0.2, 5, &axis) == 1);
    assert(axis.minimum >= 0.0);
    assert(chart_linear_axis(NAN, 1.0, 5, &axis) == 0);
    assert(chart_linear_axis(2.0, 1.0, 5, &axis) == 0);
    assert(chart_linear_axis(1.0, INFINITY, 5, &axis) == 0);
}

static void testLogAxis() {
    ChartAxis axis = {};
    assert(chart_log_axis(0.005, 0.5, &axis) == 1);
    assert(axis.logarithmic);
    assert(axis.minimum < 0.005 && axis.maximum > 0.5);
    const double a = chart_axis_position(&axis, 0.005);
    const double b = chart_axis_position(&axis, 0.05);
    const double c = chart_axis_position(&axis, 0.5);
    assert(near(b - a, c - b));
    assert(a > 0.0 && c < 1.0);
    assert(chart_axis_position(&axis, 0.0) == -1.0);
    assert(chart_axis_position(&axis, -1.0) == -1.0);

    double ticks[16];
    int count = chart_axis_ticks(&axis, ticks, 16);
    assert(count >= 2 && count <= CHART_LOG_MAX_TICKS);
    for (int index = 1; index < count; ++index) {
        assert(ticks[index] > ticks[index - 1]);
    }
    assert(chart_tick_decimals(&axis, 0.01) == 3);
    assert(chart_tick_decimals(&axis, 0.5) == 2);

    assert(chart_log_axis(0.041, 0.043, &axis) == 1);
    count = chart_axis_ticks(&axis, ticks, 16);
    assert(count == 2);
    assert(near(ticks[0], axis.minimum) && near(ticks[1], axis.maximum));

    assert(chart_log_axis(0.1, 0.1, &axis) == 1);
    assert(axis.minimum < 0.1 && axis.maximum > 0.1);
    assert(chart_log_axis(0.0, 0.1, &axis) == 0);
    assert(chart_log_axis(-0.1, 0.1, &axis) == 0);

    assert(chart_log_axis(0.00001, 10.0, &axis) == 1);
    count = chart_axis_ticks(&axis, ticks, 16);
    assert(count <= CHART_LOG_MAX_TICKS);
}

static void testDistinctLabelDecimals() {
    const double close[] = {2512345.0, 2517890.0, 2545000.0};
    assert(chart_distinct_label_decimals(close, 3, 1.0e6, 1, 3) == 2);
    const double closer[] = {2512345.0, 2512900.0};
    assert(chart_distinct_label_decimals(closer, 2, 1.0e6, 1, 3) == 3);
    const double same_label[] = {2512345.0, 2512350.0};
    assert(chart_distinct_label_decimals(same_label, 2, 1.0e6, 1, 3) == 4);
    const double equal[] = {2000000.0, 2000000.0, 2100000.0};
    assert(chart_distinct_label_decimals(equal, 3, 1.0e6, 1, 3) == 1);
}

static void testGroupEqualValues() {
    const double targets[] = {0.045, 0.1, 0.045};
    const int present[] = {1, 1, 1};
    int group_of[3];
    assert(chart_group_equal_values(targets, present, 3, 1e-6, group_of) == 1);
    assert(group_of[0] == 0 && group_of[1] == 1 && group_of[2] == 0);

    const int partly[] = {1, 1, 0};
    assert(chart_group_equal_values(targets, partly, 3, 1e-6, group_of) == 0);
    assert(group_of[2] == -1);

    const double distinct[] = {0.045, 0.0450010};
    const int both[] = {1, 1};
    assert(chart_group_equal_values(distinct, both, 2, 1e-6, group_of) == 0);
}

int main() {
    testLinearAxisRoundTicks();
    testLinearAxisEdgeCases();
    testLogAxis();
    testDistinctLabelDecimals();
    testGroupEqualValues();
    std::printf("chart_scale_tests: all checks passed\n");
    return 0;
}
