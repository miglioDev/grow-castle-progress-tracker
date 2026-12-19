#include "gpw.h"

#include <math.h>
#include <stdlib.h>

static GpwCalculationError calculate_gpw_values(const long double *gpw_samples, int sample_count,
    long double cost_per_wave_unit, GpwAnalysis *result)
{
    if (!gpw_samples || sample_count < 1 || !result) {
        return GPW_CALCULATION_NO_SAMPLES;
    }

    long double total_gpw = 0.0L;
    long double minimum_gpw = gpw_samples[0];
    long double maximum_gpw = gpw_samples[0];
    for (int index = 0; index < sample_count; ++index) {
        const long double gpw = gpw_samples[index];
        if (!isfinite(gpw) || gpw < 0.0L) {
            return GPW_CALCULATION_NEGATIVE_SAMPLE;
        }
        total_gpw += gpw;
        if (gpw < minimum_gpw) minimum_gpw = gpw;
        if (gpw > maximum_gpw) maximum_gpw = gpw;
    }
    if (!isfinite(cost_per_wave_unit)) {
        return GPW_CALCULATION_INVALID_WAVE;
    }
    if (!isfinite(total_gpw)) {
        return GPW_CALCULATION_OVERFLOW;
    }

    result->gpw.avg = total_gpw / sample_count;
    result->gpw.max = maximum_gpw;
    result->gpw.min = minimum_gpw;
    result->profit.avg = result->gpw.avg - cost_per_wave_unit;
    result->profit.max = result->gpw.max - cost_per_wave_unit;
    result->profit.min = result->gpw.min - cost_per_wave_unit;
    result->sampleCount = sample_count;
    result->isProfitable = result->profit.avg > 0.0L;
    result->reliabilityWarning = sample_count < 5;
    return GPW_CALCULATION_OK;
}

GpwCalculationError calculate_gpw_analysis(const double *gold_samples, int sample_count,
    double wave_reached, double cost_per_wave_unit, GpwAnalysis *result)
{
    if (!gold_samples || sample_count < 1 || !result) {
        return GPW_CALCULATION_NO_SAMPLES;
    }
    if (!isfinite(wave_reached) || wave_reached <= 0.0 || !isfinite(cost_per_wave_unit)) {
        return GPW_CALCULATION_INVALID_WAVE;
    }

    long double *gpw_samples = (long double *)malloc((size_t)sample_count * sizeof(*gpw_samples));
    if (!gpw_samples) {
        return GPW_CALCULATION_ALLOCATION_FAILED;
    }
    for (int index = 0; index < sample_count; ++index) {
        const double gold = gold_samples[index];
        if (!isfinite(gold) || gold < 0.0) {
            free(gpw_samples);
            return GPW_CALCULATION_NEGATIVE_SAMPLE;
        }
        gpw_samples[index] = (long double)gold / (long double)wave_reached;
    }

    const GpwCalculationError calculation_error = calculate_gpw_values(gpw_samples, sample_count,
        (long double)cost_per_wave_unit, result);
    free(gpw_samples);
    return calculation_error;
}

GpwCalculationError calculate_gpw_sample_analysis(const GpwSample *samples, int sample_count,
    double cost_per_wave_unit, GpwAnalysis *result)
{
    if (!samples || sample_count < 1 || !result) {
        return GPW_CALCULATION_NO_SAMPLES;
    }
    if (sample_count > GPW_MAX_SAVED_SAMPLES) {
        return GPW_CALCULATION_TOO_MANY_SAMPLES;
    }

    long double *gpw_samples = (long double *)malloc((size_t)sample_count * sizeof(*gpw_samples));
    if (!gpw_samples) {
        return GPW_CALCULATION_ALLOCATION_FAILED;
    }
    for (int index = 0; index < sample_count; ++index) {
        if (samples[index].gold < 0) {
            free(gpw_samples);
            return GPW_CALCULATION_NEGATIVE_SAMPLE;
        }
        if (samples[index].wave <= 0) {
            free(gpw_samples);
            return GPW_CALCULATION_INVALID_WAVE;
        }
        gpw_samples[index] = (long double)samples[index].gold / (long double)samples[index].wave;
    }
    const GpwCalculationError calculation_error = calculate_gpw_values(gpw_samples, sample_count,
        (long double)cost_per_wave_unit, result);
    free(gpw_samples);
    return calculation_error;
}