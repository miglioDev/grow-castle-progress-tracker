#include "../include/chart_scale.h"

#include <math.h>

// absorbs floating point error when snapping to ticks.
#define CHART_SNAP_EPSILON 1e-9

static int clamp_decimals(int decimals)
{
    if (decimals < 0) {
        return 0;
    }
    return decimals > CHART_MAX_DECIMALS ? CHART_MAX_DECIMALS : decimals;
}

static double nice_step(double raw_step)
{
    const double magnitude = pow(10.0, floor(log10(raw_step)));
    const double normalized = raw_step / magnitude;
    double nice = 10.0;
    if (normalized <= 1.0 + CHART_SNAP_EPSILON) {
        nice = 1.0;
    } else if (normalized <= 2.0 + CHART_SNAP_EPSILON) {
        nice = 2.0;
    } else if (normalized <= 5.0 + CHART_SNAP_EPSILON) {
        nice = 5.0;
    }
    return nice * magnitude;
}

int chart_linear_axis(double low, double high, int target_ticks, ChartAxis *axis)
{
    if (!axis || !isfinite(low) || !isfinite(high) || low > high) {
        return 0;
    }
    const int non_negative = low >= 0.0;
    const double span = high - low;
    if (span > 0.0) {
        low -= span * CHART_LINEAR_PADDING_SHARE;
        high += span * CHART_LINEAR_PADDING_SHARE;
    } else {
        const double padding = high != 0.0 ? fabs(high) * CHART_FLAT_PADDING_SHARE : 1.0;
        low -= padding;
        high += padding;
    }
    if (non_negative && low < 0.0) {
        low = 0.0;
    }
    const int intervals = target_ticks > 2 ? target_ticks - 1 : 1;
    const double step = nice_step((high - low) / intervals);
    axis->minimum = floor(low / step + CHART_SNAP_EPSILON) * step;
    axis->maximum = ceil(high / step - CHART_SNAP_EPSILON) * step;
    if (axis->maximum <= axis->minimum) {
        axis->maximum = axis->minimum + step;
    }
    axis->step = step;
    axis->decimals = clamp_decimals((int)-floor(log10(step) + CHART_SNAP_EPSILON));
    axis->logarithmic = 0;
    return 1;
}

int chart_log_axis(double low, double high, ChartAxis *axis)
{
    if (!axis || !isfinite(low) || !isfinite(high) || low <= 0.0 || low > high) {
        return 0;
    }
    double low_log = log10(low);
    double high_log = log10(high);
    const double span = high_log - low_log;
    if (span > 0.0) {
        low_log -= span * CHART_LOG_PADDING_SHARE;
        high_log += span * CHART_LOG_PADDING_SHARE;
    } else {
        low_log -= CHART_LOG_FLAT_DECADES * 0.5;
        high_log += CHART_LOG_FLAT_DECADES * 0.5;
    }
    axis->minimum = pow(10.0, low_log);
    axis->maximum = pow(10.0, high_log);
    axis->step = 0.0;
    axis->decimals = 0;
    axis->logarithmic = 1;
    return 1;
}

double chart_axis_position(const ChartAxis *axis, double value)
{
    if (!axis || !isfinite(value)) {
        return -1.0;
    }
    if (axis->logarithmic) {
        if (value <= 0.0) {
            return -1.0;
        }
        const double bottom = log10(axis->minimum);
        return (log10(value) - bottom) / (log10(axis->maximum) - bottom);
    }
    return (value - axis->minimum) / (axis->maximum - axis->minimum);
}

static int log_ticks(const ChartAxis *axis, double *ticks, int capacity, int decades_only)
{
    static const double kMantissas[] = {1.0, 2.0, 5.0};
    const int first_power = (int)floor(log10(axis->minimum));
    const int last_power = (int)ceil(log10(axis->maximum));
    int count = 0;
    for (int power = first_power; power <= last_power; ++power) {
        for (int index = 0; index < 3; ++index) {
            if (decades_only && index > 0) {
                break;
            }
            const double tick = kMantissas[index] * pow(10.0, power);
            if (tick >= axis->minimum * (1.0 - CHART_SNAP_EPSILON)
                && tick <= axis->maximum * (1.0 + CHART_SNAP_EPSILON)) {
                if (count < capacity) {
                    ticks[count] = tick;
                }
                ++count;
            }
        }
    }
    return count;
}

int chart_axis_ticks(const ChartAxis *axis, double *ticks, int capacity)
{
    if (!axis || !ticks || capacity <= 0) {
        return 0;
    }
    int count = 0;
    if (!axis->logarithmic) {
        if (axis->step <= 0.0) {
            return 0;
        }
        const int intervals = (int)floor((axis->maximum - axis->minimum) / axis->step + 0.5);
        for (int index = 0; index <= intervals && count < capacity; ++index) {
            ticks[count++] = axis->minimum + axis->step * index;
        }
        return count;
    }

    count = log_ticks(axis, ticks, capacity, 0);
    if (count > CHART_LOG_MAX_TICKS) {
        count = log_ticks(axis, ticks, capacity, 1);
    }
    if (count < 2) {
        if (capacity < 2) {
            ticks[0] = axis->minimum;
            return 1;
        }
        ticks[0] = axis->minimum;
        ticks[1] = axis->maximum;
        return 2;
    }
    return count < capacity ? count : capacity;
}

int chart_tick_decimals(const ChartAxis *axis, double tick)
{
    if (!axis) {
        return 0;
    }
    if (!axis->logarithmic) {
        return axis->decimals;
    }
    if (!(tick > 0.0) || !isfinite(tick)) {
        return 0;
    }
    return clamp_decimals(1 - (int)floor(log10(tick) + CHART_SNAP_EPSILON));
}

int chart_distinct_label_decimals(const double *values, int count, double divisor,
    int min_decimals, int max_decimals)
{
    if (!values || count < 2 || divisor == 0.0) {
        return min_decimals;
    }
    for (int decimals = min_decimals; decimals <= max_decimals; ++decimals) {
        const double unit = pow(10.0, decimals);
        int distinct = 1;
        for (int index = 1; index < count && distinct; ++index) {
            if (values[index] == values[index - 1]) {
                continue;
            }
            const double previous = floor(values[index - 1] / divisor * unit + 0.5);
            const double current = floor(values[index] / divisor * unit + 0.5);
            distinct = previous != current;
        }
        if (distinct) {
            return decimals;
        }
    }
    return max_decimals + 1;
}

int chart_group_equal_values(const double *values, const int *present, int count,
    double relative_tolerance, int *group_of)
{
    int any_equal = 0;
    if (!values || !present || !group_of) {
        return 0;
    }
    for (int index = 0; index < count; ++index) {
        group_of[index] = -1;
        if (!present[index]) {
            continue;
        }
        group_of[index] = index;
        for (int earlier = 0; earlier < index; ++earlier) {
            if (!present[earlier]) {
                continue;
            }
            const double scale = fmax(fabs(values[index]), fabs(values[earlier]));
            if (fabs(values[index] - values[earlier]) <= relative_tolerance * scale) {
                group_of[index] = group_of[earlier];
                any_equal = 1;
                break;
            }
        }
    }
    return any_equal;
}
