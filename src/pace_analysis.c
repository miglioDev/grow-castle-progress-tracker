#include "pace_analysis.h"
#include "game_constants.h"

#include <math.h>
#include <string.h>

#define GS_NUMERATOR 100.0
#define FIXED_OVERHEAD 4.0
#define GH_MULTIPLIER (10.0 / 7.0)
#define H_MULTIPLIER (10.0 / 9.0)
#define OB_SKIP_FRACTION GAME_ORC_BAND_SKIP
#define MBF_SKIP_FRACTION GAME_FMB_BAND_SKIP
#define HISTORICAL_MONTH_DAYS 30.0

static void setValidationMessage(char *message, size_t messageSize, const char *text) {
    if (message && messageSize > 0) {
        strncpy(message, text, messageSize - 1);
        message[messageSize - 1] = '\0';
    }
}

static double getChronoMultiplier(PaceChrono chrono) {
    switch (chrono) {
        case PACE_CHRONO_NONE: return 1.00;
        case PACE_CHRONO_PASSIVE: return 1.10;
        case PACE_CHRONO_YELLOW: return 1.14;
        case PACE_CHRONO_BLUE: return 1.20;
        default: return 0.0;
    }
}

void resetPaceInputs(PaceInputs *inputs) {
    if (!inputs) {
        return;
    }

    memset(inputs, 0, sizeof(*inputs));
    inputs->gameSpeed = 2.0;
    inputs->chrono = PACE_CHRONO_NONE;
}

int validatePaceInputs(const PaceInputs *inputs, char *message, size_t messageSize) {
    if (!inputs) {
        setValidationMessage(message, messageSize, "Invalid pace input state.");
        return 0;
    }

    if (inputs->dhLevel < 0 || inputs->dhLevel > 5) {
        setValidationMessage(message, messageSize, "DH level must be between 0 and 5.");
        return 0;
    }

    if (!isfinite(inputs->gameSpeed) || inputs->gameSpeed < 2.0 || inputs->gameSpeed > 3.0) {
        setValidationMessage(message, messageSize, "Game speed must be between 2x and 3x.");
        return 0;
    }

    if (inputs->chrono < PACE_CHRONO_NONE || inputs->chrono > PACE_CHRONO_BLUE) {
        setValidationMessage(message, messageSize, "Invalid Chrono selection.");
        return 0;
    }

    if ((inputs->goldenHorn != 0 && inputs->goldenHorn != 1) ||
        (inputs->horn != 0 && inputs->horn != 1) ||
        (inputs->ob != 0 && inputs->ob != 1) ||
        (inputs->mbf != 0 && inputs->mbf != 1)) {
        setValidationMessage(message, messageSize, "Toggle values must be enabled or disabled.");
        return 0;
    }

    if (message && messageSize > 0) {
        message[0] = '\0';
    }
    return 1;
}

void calculatePaceStats(const PaceInputs *inputs, PaceStats *stats) {
    if (!inputs || !stats) {
        return;
    }

    memset(stats, 0, sizeof(*stats));
    if (!validatePaceInputs(inputs, stats->validationMessage, sizeof(stats->validationMessage))) {
        return;
    }

    double multiplier = getChronoMultiplier(inputs->chrono);
    if (inputs->goldenHorn) {
        multiplier *= GH_MULTIPLIER;
    }
    if (inputs->horn) {
        multiplier *= H_MULTIPLIER;
    }

    const double baseTimePerWave = (GS_NUMERATOR / inputs->gameSpeed) / multiplier + FIXED_OVERHEAD;
    const double rwphBase = 3600.0 / baseTimePerWave;
    double skipFraction = (double)inputs->dhLevel;
    if (inputs->ob) {
        skipFraction += OB_SKIP_FRACTION;
    }
    if (inputs->mbf) {
        skipFraction += MBF_SKIP_FRACTION;
    }

    stats->rwph = (int)round(rwphBase);
    stats->rwphExact = rwphBase;
    stats->wph = rwphBase * (1.0 + skipFraction);
    stats->wphNoBands = rwphBase * (1.0 + (double)inputs->dhLevel);
    stats->wavesPerDay = stats->wph * (double)GAME_HOURS_PER_DAY;
    stats->wavesPerSeason = stats->wph * (double)GAME_SEASON_HOURS;
    stats->isValid = 1;
}

static double historicalPeriodHours(HistoricalPacePeriod period) {
    switch (period) {
        case HISTORICAL_PACE_LAST_MONTH: return HISTORICAL_MONTH_DAYS * (double)GAME_HOURS_PER_DAY;
        case HISTORICAL_PACE_LAST_SEASON: return (double)GAME_SEASON_HOURS;
        case HISTORICAL_PACE_LAST_DAY: return (double)GAME_HOURS_PER_DAY;
        case HISTORICAL_PACE_ALL_TIME:
        default: return 0.0;
    }
}

void calculateHistoricalPaceStats(const HistoricalPacePoint *points, int count,
    HistoricalPacePeriod period, long long now, double expectedWph, HistoricalPaceStats *stats) {
    if (!stats) {
        return;
    }
    memset(stats, 0, sizeof(*stats));

    const double periodHours = historicalPeriodHours(period);
    const long long periodStart = periodHours > 0.0
        ? now - (long long)(periodHours * (double)GAME_SECONDS_PER_HOUR) : 0;
    const HistoricalPacePoint *before = NULL;
    const HistoricalPacePoint *first = NULL;
    const HistoricalPacePoint *last = NULL;
    for (int index = 0; points && index < count; ++index) {
        const HistoricalPacePoint *point = &points[index];
        if (point->time < periodStart) {
            if (periodHours > 0.0 && (!before || point->time >= before->time)) {
                before = point;
            }
            continue;
        }
        stats->entryCount++;
        stats->usesDateOnlyEntries |= !point->hasTimeOfDay;
        if (!first || point->time < first->time) {
            first = point;
        }
        if (!last || point->time > last->time) {
            last = point;
        }
    }

    // the period starts between two records: interpolate its first wave.
    const int interpolate = before && first && first->time > periodStart;
    if (!first || (first == last && !interpolate)) {
        setValidationMessage(stats->message, sizeof(stats->message),
            "At least two Player Data entries are required for the selected period.");
        return;
    }
    long long startTime = first->time;
    double startWave = (double)first->wave;
    if (interpolate) {
        const double fraction = (double)(periodStart - before->time) / (double)(first->time - before->time);
        startTime = periodStart;
        startWave = (double)before->wave + fraction * (double)(first->wave - before->wave);
        stats->entryCount++;
        stats->usesDateOnlyEntries |= !before->hasTimeOfDay;
    }

    const double elapsedHours = (double)(last->time - startTime) / (double)GAME_SECONDS_PER_HOUR;
    const double completedWaves = (double)last->wave - startWave;
    if (elapsedHours <= 0.0 || completedWaves < 0.0 || expectedWph <= 0.0) {
        setValidationMessage(stats->message, sizeof(stats->message),
            "The selected Player Data entries cannot produce a valid pace comparison.");
        return;
    }

    stats->startWave = startWave;
    stats->elapsedHours = elapsedHours;
    stats->wavesPerHour = completedWaves / elapsedHours;
    stats->wavesPerDay = stats->wavesPerHour * (double)GAME_HOURS_PER_DAY;
    stats->wavesPerSeason = stats->wavesPerHour * (double)GAME_SEASON_HOURS;
    const double expectedHours = completedWaves / expectedWph;
    stats->lostHours = elapsedHours > expectedHours ? elapsedHours - expectedHours : 0.0;
    stats->lostPercentage = (stats->lostHours / elapsedHours) * 100.0;
    stats->isValid = 1;
}
