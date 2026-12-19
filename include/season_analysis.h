#ifndef SEASON_ANALYSIS_H
#define SEASON_ANALYSIS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "game_constants.h"

typedef enum {
    SEASONAL_GOLD_AUTO = 0,
    SEASONAL_GOLD_MANUAL = 1
} SeasonalGoldMode;

typedef enum {
    WAVE_REFERENCE_SHEET = 0,
    WAVE_REFERENCE_PRECISE = 1
} WaveReference;

typedef struct {
    long double world1_gold_per_cycle;
    long double ic_cycle_factor;
    int ic_hours_include_ic_farming;
} SeasonModelParameters;

typedef struct {
    double closed_hours;
    double dragon_hm_hours;
    double tab_hours;
    long long skips;
    double kill_seconds;
    int world1_complete;
    int wheel;
    int whip;
    double fab_hours;
    int owned_days;
    int custom_golden_tree_hours;
    double golden_tree_hours;
    SeasonalGoldMode seasonal_gold_mode;
    double seasonal_gold_per_tick;
    WaveReference wave_reference;
    double uc_planner_hours;
    double uc_to_use;
    double ic_period_days;
    double unused_uc;
} SeasonInputs;

typedef struct {
    long double pace;
    long double ic_hours;
    long double uptime_hours;
    long double game_open_hours;
    long double wasted_seconds;
    long double wasted_hours;
    long double mid_wave;
    long double waves_fought;
    long double gab_waves;
    long double gab;
    long double gab_min;
    long double gab_max;
    long double tab;
    long double golden_tree;
    long double fab;
    long double ic;
    long double seasonal;
    long double income_per_season;
    long double gpw;
    long double boss_number;
    long double uc_per_hour;
    long double uc_per_season;
    long double uc_needed;
    long double uc_surplus;
    long double maintenance_time_seconds;
    long double time_to_use_seconds;
    long double uc_used;
    long double tab_cost_per_kill;
    long double daily_gain_of_kill;
    long double return_point_days;
    long double golden_tree_hours;
    long double gab_quota;
    long double tab_quota;
    long double golden_tree_quota;
    long double fab_quota;
    long double ic_quota;
    long double seasonal_quota;
    int has_gab;   // 0 without gpw samples: gab and total income are not available
    int has_kill_planning;
    int is_valid;
    char validation_message[256];
} SeasonAnalysis;

typedef struct {
    int period;
    long double day;
    long double wave;
    long double level;
    long double ratio;          // level / wave, not x1000
    int has_change;
    long double change;
} IcProgressionRow;

typedef struct {
    int is_valid;
    long double waves_per_period;
    long double uc_per_period;
    long double max_ic_ratio;
    int row_count;
    IcProgressionRow rows[GAME_IC_PROGRESSION_ROWS];
} IcProgression;

void reset_season_inputs(SeasonInputs *inputs);
int season_inputs_equal(const SeasonInputs *left, const SeasonInputs *right);
void calculate_ic_progression(long double wave, long double ic_level, long double pace,
    long double uc_per_season, double period_days, double unused_uc, IcProgression *result);
int validate_season_inputs(const SeasonInputs *inputs, char *message, size_t message_size);
void calculate_season_analysis(const SeasonInputs *inputs, long double wave, long double ic_level,
    int dh_level, long double rwph, long double band_skip, long double game_speed,
    long double gpw_average, long double gpw_minimum, long double gpw_maximum,
    SeasonAnalysis *result);
void calculate_season_analysis_without_gpw(const SeasonInputs *inputs, long double wave,
    long double ic_level, int dh_level, long double rwph, long double band_skip,
    long double game_speed, SeasonAnalysis *result);
void calculate_season_analysis_with_parameters(const SeasonInputs *inputs, long double wave,
    long double ic_level, int dh_level, long double rwph, long double band_skip,
    long double game_speed, long double gpw_average, long double gpw_minimum,
    long double gpw_maximum, const SeasonModelParameters *parameters, SeasonAnalysis *result);

#ifdef __cplusplus
}
#endif

#endif
