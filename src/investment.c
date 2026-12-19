#include "investment.h"
#include "game_constants.h"

#include <math.h>

static int is_valid_positive(long double value)
{
    return isfinite(value) && value > 0.0L;
}

InvestmentMetrics calculate_investment_metrics(UnitType unit_type, long long current_level,
    double target_ratio, long long current_wave, double pace_wph, double hours_in_period)
{
    return calculate_investment_metrics_at_wave(unit_type, current_level, target_ratio,
        (long double)current_wave,
        (long double)current_wave + (long double)pace_wph * (long double)hours_in_period);
}

InvestmentMetrics calculate_investment_metrics_at_wave(UnitType unit_type, long long current_level,
    double target_ratio, long double current_wave, long double projected_wave)
{
    InvestmentMetrics metrics = {0};
    const long double target_level = (long double)target_ratio * current_wave;
    const long double projected_target_level = (long double)target_ratio * projected_wave;
    const long double target_cost = cost_function(unit_type, target_level);

    metrics.investment_gold = cost_function(unit_type, (long double)current_level);
    metrics.cost_to_target_now = target_cost - metrics.investment_gold;
    if (metrics.cost_to_target_now < 0.0L) {
        metrics.cost_to_target_now = 0.0L;
    }

    metrics.cost_to_target_next_period = cost_function(unit_type, projected_target_level) - target_cost;
    if (metrics.cost_to_target_next_period < 0.0L) {
        metrics.cost_to_target_next_period = 0.0L;
    }
    return metrics;
}

int calculate_ratio_cost_totals(const UnitTarget *units, int count, long double wave,
    long double season_pace, RatioCostTotals *totals)
{
    if (!totals) {
        return 0;
    }
    *totals = (RatioCostTotals){0};
    if (count < 0 || (count > 0 && !units) || !isfinite(wave) || wave <= 0.0L
        || !isfinite(season_pace) || season_pace < 0.0L) {
        return 0;
    }
    for (int index = 0; index < count; ++index) {
        const InvestmentMetrics metrics = calculate_investment_metrics_at_wave(units[index].unit_type,
            units[index].level, units[index].target_ratio, wave, wave + season_pace);
        totals->total_investment += metrics.investment_gold;
        totals->cost_to_target_now += metrics.cost_to_target_now;
        totals->maintenance_cost += metrics.cost_to_target_next_period;
        totals->desired_gold += cost_function(units[index].unit_type,
            (long double)units[index].target_ratio * wave);
    }
    return isfinite(totals->total_investment) && isfinite(totals->maintenance_cost)
        && isfinite(totals->desired_gold);
}

long double calculate_season_balance(long double income_per_season, long double maintenance_cost)
{
    return income_per_season - maintenance_cost;
}

void calculate_investment_percentages(InvestmentMetrics *metrics, int count)
{
    if (!metrics || count <= 0) {
        return;
    }

    long double total_investment = 0.0L;
    for (int index = 0; index < count; ++index) {
        total_investment += metrics[index].investment_gold;
    }

    for (int index = 0; index < count; ++index) {
        metrics[index].investment_percent = total_investment > 0.0L
            ? metrics[index].investment_gold / total_investment
            : 0.0L;
    }
}

GoldPowerStatus calculate_gold_power_metrics(const GoldPowerInput *input, GoldPowerMetrics *metrics)
{
    const long double K = GAME_GP_K;
    long double wave_squared_factor;
    long double current_power;
    long double future_power_without_spending;
    long double power_loss_per_season;
    long double power_gain = 0.0L;
    long double max_power = 0.0L;
    long double max_power_gold_gap = 0.0L;

    if (!input || !metrics || !is_valid_positive(input->wave)) {
        return GOLD_POWER_INVALID_WAVE;
    }
    if (!is_valid_positive(input->waves_per_season)) {
        return GOLD_POWER_INVALID_PACE;
    }
    if (!is_valid_positive(input->total_investment_gold)) {
        return GOLD_POWER_INVALID_TOTAL_GOLD;
    }
    if (input->has_saved_gold && (!isfinite(input->saved_gold) || input->saved_gold < 0.0L)) {
        return GOLD_POWER_INVALID_SAVED_GOLD;
    }
    if (input->has_target_gold && (!isfinite(input->target_gold) || input->target_gold < 0.0L)) {
        return GOLD_POWER_INVALID_TARGET_GOLD;
    }
    if (input->has_saved_tab_hours && (!isfinite(input->saved_tab_hours) || input->saved_tab_hours < 0.0L
        || !is_valid_positive(input->rwph))) {
        return GOLD_POWER_INVALID_SAVED_TAB_HOURS;
    }

    *metrics = (GoldPowerMetrics){0};
    wave_squared_factor = input->wave * input->wave * K;
    current_power = (long double)input->total_investment_gold / wave_squared_factor;
    future_power_without_spending = (long double)input->total_investment_gold
        / (((long double)input->wave + input->waves_per_season)
            * ((long double)input->wave + input->waves_per_season) * K);
    power_loss_per_season = future_power_without_spending - current_power;
    metrics->has_season_income = is_valid_positive(input->gold_per_season) ? 1 : 0;
    if (metrics->has_season_income) {
        power_gain = (long double)input->gold_per_season
            / (((long double)input->wave + input->waves_per_season)
                * ((long double)input->wave + input->waves_per_season) * K);
        max_power = (long double)input->gold_per_season
            / ((long double)input->waves_per_season * K * input->wave * 2.0L);
        max_power_gold_gap = (max_power - current_power) * wave_squared_factor;
    }
    metrics->current_power = current_power;
    metrics->future_power_without_spending = future_power_without_spending;
    metrics->power_loss_per_season = power_loss_per_season;
    metrics->power_gain = power_gain;
    metrics->max_power = max_power;
    metrics->max_power_gold_gap = max_power_gold_gap;

    if (!isfinite(wave_squared_factor) || !isfinite(metrics->current_power)
        || !isfinite(metrics->future_power_without_spending)
        || !isfinite(metrics->power_loss_per_season) || !isfinite(metrics->power_gain)
        || !isfinite(metrics->max_power) || !isfinite(metrics->max_power_gold_gap)
        ) {
        return GOLD_POWER_CALCULATION_OVERFLOW;
    }

    if (metrics->current_power != 0.0L) {
        metrics->power_loss_percent = 1.0L - (metrics->future_power_without_spending / metrics->current_power);
        metrics->power_gain_percent = metrics->power_gain / metrics->current_power;
    }

    if (input->has_saved_gold || input->has_saved_tab_hours) {
        metrics->has_power_with_saved_gold = 1;
        metrics->has_saved_gold_gap = 1;
        const long double saved_gold = input->has_saved_gold ? (long double)input->saved_gold : 0.0L;
        const long double saved_tab_gold = input->has_saved_tab_hours
            ? (long double)input->rwph * GAME_GAB_COST_PER_WAVE * (long double)input->wave
                * (long double)input->saved_tab_hours
            : 0.0L;
        metrics->saved_tab_gold = saved_tab_gold;
        const long double power_with_saved_gold = ((long double)input->total_investment_gold + saved_gold
            + saved_tab_gold) / wave_squared_factor;
        metrics->power_with_saved_gold = power_with_saved_gold;
        metrics->saved_gold_gap = (power_with_saved_gold - current_power) * wave_squared_factor;
        if (!isfinite(metrics->power_with_saved_gold) || !isfinite(metrics->saved_gold_gap)) {
            return GOLD_POWER_CALCULATION_OVERFLOW;
        }
    }
    if (input->has_target_gold) {
        metrics->has_target_power = 1;
        metrics->has_target_gold_gap = 1;
        const long double target_power = (long double)input->target_gold / wave_squared_factor;
        metrics->target_power = target_power;
        metrics->target_gold_gap = (target_power - current_power) * wave_squared_factor;
        if (!isfinite(metrics->target_power) || !isfinite(metrics->target_gold_gap)) {
            return GOLD_POWER_CALCULATION_OVERFLOW;
        }
    }
    return GOLD_POWER_OK;
}