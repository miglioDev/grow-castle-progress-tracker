#ifndef SETTINGS_STORE_H
#define SETTINGS_STORE_H

#include <stddef.h>

#include "wave_api.h"

typedef struct {
    int theme;
    int palette;
    float background_red;
    float background_green;
    float background_blue;
    int decimal_separator;
    int thousands_separator;
    int decimal_places;
    int font_size;
    int high_contrast;
    int appearance_format;
    int gold_distribution_chart;
} AppSettings;

enum {
    GOLD_DISTRIBUTION_CHART_BARS = 0,
    GOLD_DISTRIBUTION_CHART_HISTOGRAM = 1,
    GOLD_DISTRIBUTION_CHART_PIE = 2,
    GOLD_DISTRIBUTION_CHART_COUNT = 3
};

enum {
    ECONOMY_PACE_HISTORICAL = 0,
    ECONOMY_PACE_RESULTS = 1,
    ECONOMY_PACE_SEASON_MODEL = 2
};

// include flags keep their value even when switched off.
typedef struct {
    int gp_use_calculated_income;
    int gp_pace_source;
    long long gp_season_income;
    int gp_include_saved_gold;
    long long gp_saved_gold;
    int gp_include_saved_tab_hours;
    double gp_saved_tab_hours;
    int gp_use_manual_desired_gold;
    long long gp_manual_desired_gold;
    int investment_pace_source;
    int projection_days;
    int observed_use_correction;
    long long observed_skips_done;
    double observed_tab_hours_used;
} EconomyInputs;

#ifdef __cplusplus
extern "C" {
#endif

void reset_economy_inputs(EconomyInputs *inputs);
int validate_economy_inputs(const EconomyInputs *inputs);
int economy_inputs_equal(const EconomyInputs *left, const EconomyInputs *right);
int load_economy_inputs(EconomyInputs *inputs);
int save_economy_inputs(const EconomyInputs *inputs);

int initialize_settings_store(char *error_message, size_t error_size);
void reset_app_settings(AppSettings *settings);
int normalize_appearance_settings(AppSettings *settings, int system_mode);
int load_app_settings(AppSettings *settings);
int save_app_settings(const AppSettings *settings);

int load_wave_api_settings(WaveApiSettings *settings);
// sample can be null. one atomic write.
int save_wave_api_state(const WaveApiSettings *settings, const WaveSample *sample, int *sample_added);
// allocates samples_out, returns the count or -1 on error.
int load_wave_samples(WaveSample **samples_out);
int clear_wave_samples(void);

#ifdef __cplusplus
}
#endif

#endif
