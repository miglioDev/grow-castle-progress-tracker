#ifndef GPW_H
#define GPW_H

#ifdef __cplusplus
extern "C" {
#endif

#define GPW_TIMESTAMP_LENGTH 32
#define GPW_MAX_SAVED_SAMPLES 4096

typedef struct {
    char timestamp[GPW_TIMESTAMP_LENGTH];
    long long wave;
    long long gold;
} GpwSample;

typedef struct {
    long double avg;
    long double max;
    long double min;
} GpwRange;

typedef struct {
    GpwRange gpw;
    GpwRange profit;
    int sampleCount;
    int isProfitable;
    int reliabilityWarning;
} GpwAnalysis;

typedef enum {
    GPW_CALCULATION_OK = 0,
    GPW_CALCULATION_NO_SAMPLES,
    GPW_CALCULATION_NEGATIVE_SAMPLE,
    GPW_CALCULATION_INVALID_WAVE,
    GPW_CALCULATION_ALLOCATION_FAILED,
    GPW_CALCULATION_TOO_MANY_SAMPLES,
    GPW_CALCULATION_OVERFLOW
} GpwCalculationError;

GpwCalculationError calculate_gpw_analysis(const double *gold_samples, int sample_count,
    double wave_reached, double cost_per_wave_unit, GpwAnalysis *result);
GpwCalculationError calculate_gpw_sample_analysis(const GpwSample *samples, int sample_count,
    double cost_per_wave_unit, GpwAnalysis *result);

#ifdef __cplusplus
}
#endif

#endif