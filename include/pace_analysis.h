#ifndef PACE_ANALYSIS_H
#define PACE_ANALYSIS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

typedef enum {
    PACE_CHRONO_NONE = 0,
    PACE_CHRONO_PASSIVE,
    PACE_CHRONO_YELLOW,
    PACE_CHRONO_BLUE
} PaceChrono;

typedef struct {
    int dhLevel;
    int goldenHorn;
    int horn;
    double gameSpeed;
    PaceChrono chrono;
    int ob;
    int mbf;
} PaceInputs;

typedef struct {
    int rwph;
    double rwphExact;
    double wph;
    double wphNoBands;              // without the tab bands
    double wavesPerDay;
    double wavesPerSeason;
    int isValid;
    char validationMessage[256];
} PaceStats;

// same order as the history period list.
typedef enum {
    HISTORICAL_PACE_ALL_TIME = 0,
    HISTORICAL_PACE_LAST_MONTH,
    HISTORICAL_PACE_LAST_SEASON,
    HISTORICAL_PACE_LAST_DAY
} HistoricalPacePeriod;

// times are unix seconds.
typedef struct {
    long long time;
    long long wave;
    int hasTimeOfDay;
} HistoricalPacePoint;

typedef struct {
    double wavesPerHour;
    double wavesPerDay;
    double wavesPerSeason;
    double lostHours;
    double lostPercentage;
    double elapsedHours;
    double startWave;
    int entryCount;
    int usesDateOnlyEntries;
    int isValid;
    char message[256];
} HistoricalPaceStats;

void resetPaceInputs(PaceInputs *inputs);
int validatePaceInputs(const PaceInputs *inputs, char *message, size_t messageSize);
void calculatePaceStats(const PaceInputs *inputs, PaceStats *stats);
// points can be in any order.
void calculateHistoricalPaceStats(const HistoricalPacePoint *points, int count,
    HistoricalPacePeriod period, long long now, double expectedWph, HistoricalPaceStats *stats);

#ifdef __cplusplus
}
#endif

#endif