#ifndef CHART_SCALE_H
#define CHART_SCALE_H

#ifdef __cplusplus
extern "C" {
#endif

#define CHART_LINEAR_PADDING_SHARE 0.05
#define CHART_FLAT_PADDING_SHARE 0.10
#define CHART_LOG_PADDING_SHARE 0.04
#define CHART_LOG_FLAT_DECADES 0.10
#define CHART_LOG_MAX_TICKS 7
#define CHART_MAX_DECIMALS 8

typedef struct {
    double minimum;
    double maximum;
    double step;
    int decimals;
    int logarithmic;
} ChartAxis;

// linear axis with round ticks, returns 0 on invalid input.
int chart_linear_axis(double low, double high, int target_ticks, ChartAxis *axis);

// log axis, needs 0 < low <= high.
int chart_log_axis(double low, double high, ChartAxis *axis);

// 0 = bottom, 1 = top, -1 when the value cannot be drawn.
double chart_axis_position(const ChartAxis *axis, double value);

int chart_axis_ticks(const ChartAxis *axis, double *ticks, int capacity);

int chart_tick_decimals(const ChartAxis *axis, double tick);

int chart_distinct_label_decimals(const double *values, int count, double divisor,
    int min_decimals, int max_decimals);

// group_of[i] is the index of the first equal value, -1 when absent.
int chart_group_equal_values(const double *values, const int *present, int count,
    double relative_tolerance, int *group_of);

#ifdef __cplusplus
}
#endif

#endif
