#include "pace_analysis.h"

#include <cassert>
#include <cmath>
#include <cstdio>

static void testBasePace() {
    PaceInputs inputs = {0};
    resetPaceInputs(&inputs);

    PaceStats stats = {0};
    calculatePaceStats(&inputs, &stats);

    assert(stats.isValid == 1);
    assert(stats.rwph == 67);
    assert(fabs(stats.wph - 66.6666666667) < 1e-6);
    assert(fabs(stats.wavesPerDay - 1600.0) < 1e-6);
    assert(fabs(stats.wavesPerSeason - 8000.0) < 1e-6);
}

static void testAdditiveSkips() {
    PaceInputs inputs = {0};
    resetPaceInputs(&inputs);
    inputs.dhLevel = 2;
    inputs.ob = 1;
    inputs.mbf = 1;

    PaceStats stats = {0};
    calculatePaceStats(&inputs, &stats);

    assert(stats.isValid == 1);
    assert(fabs(stats.wph - 240.0) < 1e-6);
    assert(fabs(stats.wphNoBands - 200.0) < 1e-6);
}

static void testSpeedBonuses() {
    PaceInputs inputs = {0};
    resetPaceInputs(&inputs);
    inputs.gameSpeed = 3;
    inputs.goldenHorn = 1;
    inputs.horn = 1;
    inputs.chrono = PACE_CHRONO_BLUE;

    PaceStats stats = {0};
    calculatePaceStats(&inputs, &stats);

    assert(stats.isValid == 1);
        assert(stats.rwph == 167);
        assert(fabs(stats.wph - 167.4418604651) < 1e-6);
}

static void testInvalidInputs() {
    PaceInputs inputs = {0};
    resetPaceInputs(&inputs);
    inputs.gameSpeed = 1;

    PaceStats stats = {0};
    calculatePaceStats(&inputs, &stats);

    assert(stats.isValid == 0);
    assert(stats.validationMessage[0] != '\0');
}

static void testDecimalGameSpeed() {
    PaceInputs inputs = {};
    resetPaceInputs(&inputs);
    inputs.gameSpeed = 2.4;

    PaceStats stats = {};
    calculatePaceStats(&inputs, &stats);

    assert(stats.isValid == 1);
    assert(std::fabs(stats.rwphExact - 3600.0 / (100.0 / 2.4 + 4.0)) < 1e-9);
}

static const long long kHour = 3600;
static const long long kNow = 1000000 * kHour;

static HistoricalPaceStats historical(const HistoricalPacePoint* points, int count,
    HistoricalPacePeriod period, double expected_wph = 400.0) {
    HistoricalPaceStats stats = {};
    calculateHistoricalPaceStats(points, count, period, kNow, expected_wph, &stats);
    return stats;
}

static void testHistoricalAllTime() {
    const HistoricalPacePoint points[] = {
        {kNow - 10 * kHour, 20000, 1}, {kNow - 110 * kHour, 10000, 0}, {kNow - 50 * kHour, 12000, 1}
    };
    const HistoricalPaceStats stats = historical(points, 3, HISTORICAL_PACE_ALL_TIME);
    assert(stats.isValid == 1 && stats.entryCount == 3 && stats.usesDateOnlyEntries == 1);
    assert(fabs(stats.wavesPerHour - 100.0) < 1e-9);
    assert(fabs(stats.wavesPerDay - 2400.0) < 1e-9);
    assert(fabs(stats.wavesPerSeason - 12000.0) < 1e-9);
    assert(fabs(stats.lostHours - 75.0) < 1e-9);
    assert(fabs(stats.lostPercentage - 75.0) < 1e-9);
}

// one record in the last 24 hours: the start wave is interpolated.
static void testHistoricalLastDayWithOneRecord() {
    const HistoricalPacePoint points[] = {
        {kNow - 100 * kHour, 1000, 1}, {kNow - 28 * kHour, 10000, 1}, {kNow - 4 * kHour, 12400, 1}
    };
    const HistoricalPaceStats stats = historical(points, 3, HISTORICAL_PACE_LAST_DAY);
    assert(stats.isValid == 1 && stats.entryCount == 2);
    assert(fabs(stats.startWave - 10400.0) < 1e-9);
    assert(fabs(stats.elapsedHours - 20.0) < 1e-9);
    assert(fabs(stats.wavesPerHour - 100.0) < 1e-9);
    assert(fabs(stats.lostHours - 15.0) < 1e-9);
}

static void testHistoricalLastDayWithCloseRecords() {
    const HistoricalPacePoint points[] = {
        {kNow - 48 * kHour, 10000, 1}, {kNow - 2 * kHour, 14600, 1}, {kNow - 2 * kHour + 600, 14600, 1}
    };
    const HistoricalPaceStats stats = historical(points, 3, HISTORICAL_PACE_LAST_DAY);
    assert(stats.isValid == 1 && stats.entryCount == 3);
    assert(fabs(stats.startWave - 12400.0) < 1e-9);
    assert(fabs(stats.wavesPerHour - 2200.0 / (22.0 + 1.0 / 6.0)) < 1e-9);
}

static void testHistoricalPeriodLimits() {
    const HistoricalPacePoint exact[] = {
        {kNow - 200 * kHour, 0, 1}, {kNow - 120 * kHour, 5000, 1}, {kNow, 17000, 1}
    };
    HistoricalPaceStats stats = historical(exact, 3, HISTORICAL_PACE_LAST_SEASON);
    assert(stats.isValid == 1 && stats.entryCount == 2);
    assert(stats.startWave == 5000.0 && stats.wavesPerHour == 100.0);
    stats = historical(exact + 1, 2, HISTORICAL_PACE_LAST_MONTH);
    assert(stats.isValid == 1 && stats.entryCount == 2 && stats.wavesPerHour == 100.0);
    stats = historical(exact + 1, 2, HISTORICAL_PACE_ALL_TIME, 50.0);
    assert(stats.isValid == 1 && stats.lostHours == 0.0);
}

static void testHistoricalWithoutResult() {
    const HistoricalPacePoint points[] = {{kNow - 50 * kHour, 1000, 1}, {kNow - 30 * kHour, 2000, 1}};
    HistoricalPaceStats stats = historical(points, 2, HISTORICAL_PACE_LAST_DAY);
    assert(stats.isValid == 0 && stats.message[0] != '\0');
    assert(historical(points, 1, HISTORICAL_PACE_ALL_TIME).isValid == 0);
    assert(historical(nullptr, 0, HISTORICAL_PACE_ALL_TIME).isValid == 0);
    assert(historical(points, 2, HISTORICAL_PACE_ALL_TIME, 0.0).isValid == 0);
    const HistoricalPacePoint decreasing[] = {{kNow - 20 * kHour, 2000, 1}, {kNow, 1000, 1}};
    assert(historical(decreasing, 2, HISTORICAL_PACE_LAST_DAY).isValid == 0);
}

// ob and mbf must not change the lost time.
static void testHistoricalLostTimeIgnoresBands() {
    PaceInputs inputs = {};
    resetPaceInputs(&inputs);
    inputs.dhLevel = 2;
    PaceStats without_bands = {};
    calculatePaceStats(&inputs, &without_bands);
    assert(without_bands.wphNoBands == without_bands.wph);
    inputs.ob = 1;
    inputs.mbf = 1;
    PaceStats with_bands = {};
    calculatePaceStats(&inputs, &with_bands);

    const HistoricalPacePoint points[] = {{kNow - 80 * kHour, 0, 1}, {kNow, 10000, 1}};
    const HistoricalPaceStats off = historical(points, 2, HISTORICAL_PACE_ALL_TIME, without_bands.wphNoBands);
    const HistoricalPaceStats on = historical(points, 2, HISTORICAL_PACE_ALL_TIME, with_bands.wphNoBands);
    assert(fabs(on.lostHours - 30.0) < 1e-9);
    assert(on.lostHours == off.lostHours);
}

int main() {
    testBasePace();
    testAdditiveSkips();
    testSpeedBonuses();
    testInvalidInputs();
    testDecimalGameSpeed();
    testHistoricalAllTime();
    testHistoricalLastDayWithOneRecord();
    testHistoricalLastDayWithCloseRecords();
    testHistoricalPeriodLimits();
    testHistoricalWithoutResult();
    testHistoricalLostTimeIgnoresBands();
    std::printf("pace_analysis_tests: all checks passed\n");
    return 0;
}