#include "gpw.h"

#include <cassert>
#include <cfloat>
#include <cmath>
#include <cstdio>

static void testKnownProfitableSample()
{
    const double samples[] = {137970.9};
    GpwAnalysis analysis = {};
    const GpwCalculationError error = calculate_gpw_analysis(samples, 1, 262.46, 456.0, &analysis);

    assert(error == GPW_CALCULATION_OK);
    assert(fabs(analysis.gpw.avg - 525.68) < 0.01);
    assert(fabs(analysis.profit.avg - 69.68) < 0.01);
    assert(analysis.isProfitable);
    assert(analysis.reliabilityWarning);
}

static void testSampleRanges()
{
    const double samples[] = {100.0, 200.0, 300.0, 400.0, 500.0};
    GpwAnalysis analysis = {};

    assert(calculate_gpw_analysis(samples, 5, 100.0, 3.0, &analysis) == GPW_CALCULATION_OK);
    assert(analysis.sampleCount == 5);
    assert(fabs(analysis.gpw.min - 1.0) < 1e-6);
    assert(fabs(analysis.gpw.avg - 3.0) < 1e-6);
    assert(fabs(analysis.gpw.max - 5.0) < 1e-6);
    assert(fabs(analysis.profit.avg) < 1e-6);
    assert(!analysis.isProfitable);
    assert(!analysis.reliabilityWarning);
}

static void testValidation()
{
    const double negative_samples[] = {100.0, -1.0};
    const double non_finite_samples[] = {100.0, NAN};
    GpwAnalysis analysis = {};

    assert(calculate_gpw_analysis(NULL, 0, 100.0, 456.0, &analysis) == GPW_CALCULATION_NO_SAMPLES);
    assert(calculate_gpw_analysis(negative_samples, 2, 100.0, 456.0, &analysis) == GPW_CALCULATION_NEGATIVE_SAMPLE);
    assert(calculate_gpw_analysis(non_finite_samples, 2, 100.0, 456.0, &analysis) == GPW_CALCULATION_NEGATIVE_SAMPLE);
    assert(calculate_gpw_analysis(negative_samples, 2, NAN, 456.0, &analysis) == GPW_CALCULATION_INVALID_WAVE);
    const double overflowing_samples[] = {DBL_MAX, DBL_MAX};
    // only overflows where long double is double (msvc).
    if (sizeof(long double) > sizeof(double)) {
        assert(calculate_gpw_analysis(overflowing_samples, 2, 1.0, 456.0, &analysis) == GPW_CALCULATION_OK);
    } else {
        assert(calculate_gpw_analysis(overflowing_samples, 2, 1.0, 456.0, &analysis) == GPW_CALCULATION_OVERFLOW);
    }
    assert(calculate_gpw_analysis(negative_samples, 2, 100.0, INFINITY, &analysis) == GPW_CALCULATION_INVALID_WAVE);
}

static void testSamplesNormalizeToTheirSavedWave()
{
    const GpwSample samples[] = {
        {"2026-11-28T10:00:00", 1000000, 576000000},
        {"2026-11-29T10:00:00", 2000000, 1152000000}
    };
    GpwAnalysis analysis = {};
    assert(calculate_gpw_sample_analysis(samples, 2, 456.0, &analysis) == GPW_CALCULATION_OK);
    assert(std::fabs(analysis.gpw.avg - 576.0) < 1e-9);
    assert(std::fabs(analysis.gpw.min - 576.0) < 1e-9);
    assert(std::fabs(analysis.gpw.max - 576.0) < 1e-9);
}

// gold above 2^53 must keep its units.
static void testGoldAboveDoublePrecision()
{
    if (sizeof(long double) <= sizeof(double)) {
        return;
    }
    const GpwSample samples[] = {
        {"2026-11-28T10:00:00", 1, 9007199254740993LL}
    };
    GpwAnalysis analysis = {};
    assert(calculate_gpw_sample_analysis(samples, 1, 456.0, &analysis) == GPW_CALCULATION_OK);
    assert(analysis.gpw.avg == 9007199254740993.0L);
    assert(analysis.profit.avg == 9007199254740993.0L - 456.0L);
}

int main()
{
    testKnownProfitableSample();
    testSampleRanges();
    testValidation();
    testSamplesNormalizeToTheirSavedWave();
    testGoldAboveDoublePrecision();
    std::printf("gpw_tests: all checks passed\n");
    return 0;
}