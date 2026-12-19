#ifndef INVESTMENT_H
#define INVESTMENT_H

#include "upgrading.h"

#ifdef __cplusplus
extern "C" {
#endif

// gold is long double: it goes beyond the exact range of double.
typedef struct {
    long double investment_gold;
    long double investment_percent;
    long double cost_to_target_now;
    long double cost_to_target_next_period;
} InvestmentMetrics;

typedef enum {
    GOLD_POWER_OK = 0,
    GOLD_POWER_INVALID_WAVE,
    GOLD_POWER_INVALID_PACE,
    GOLD_POWER_INVALID_TOTAL_GOLD,
    GOLD_POWER_INVALID_SAVED_GOLD,
    GOLD_POWER_INVALID_TARGET_GOLD,
    GOLD_POWER_INVALID_SAVED_TAB_HOURS,
    GOLD_POWER_CALCULATION_OVERFLOW
} GoldPowerStatus;

typedef struct {
    long double wave;
    long double waves_per_season;
    long double total_investment_gold;
    long double gold_per_season; // not above 0 = not available
    int has_saved_gold;
    long double saved_gold;
    int has_target_gold;
    long double target_gold;
    int has_saved_tab_hours;
    long double saved_tab_hours;
    long double rwph;
} GoldPowerInput;

typedef struct {
    long double current_power;
    long double future_power_without_spending;
    long double power_loss_per_season;
    int has_season_income; // 0: power_gain and max_power are not available
    long double power_gain;
    long double max_power;
    long double max_power_gold_gap;
    long double power_loss_percent;
    long double power_gain_percent;
    int has_power_with_saved_gold;
    long double power_with_saved_gold;
    int has_saved_gold_gap;
    long double saved_gold_gap;
    long double saved_tab_gold;
    int has_target_power;
    long double target_power;
    int has_target_gold_gap;
    long double target_gold_gap;
} GoldPowerMetrics;

typedef struct {
    UnitType unit_type;
    long long level;
    double target_ratio;
} UnitTarget;

typedef struct {
    long double total_investment;
    long double cost_to_target_now;
    long double maintenance_cost;
    long double desired_gold;
} RatioCostTotals;

InvestmentMetrics calculate_investment_metrics(UnitType unit_type, long long current_level,
    double target_ratio, long long current_wave, double pace_wph, double hours_in_period);
InvestmentMetrics calculate_investment_metrics_at_wave(UnitType unit_type, long long current_level,
    double target_ratio, long double current_wave, long double projected_wave);
int calculate_ratio_cost_totals(const UnitTarget *units, int count, long double wave,
    long double season_pace, RatioCostTotals *totals);
// positive = the income covers the maintenance cost.
long double calculate_season_balance(long double income_per_season, long double maintenance_cost);
void calculate_investment_percentages(InvestmentMetrics *metrics, int count);
GoldPowerStatus calculate_gold_power_metrics(const GoldPowerInput *input, GoldPowerMetrics *metrics);

#ifdef __cplusplus
}
#endif

#endif