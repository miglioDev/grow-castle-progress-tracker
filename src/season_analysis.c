#include "season_analysis.h"

#include "game_constants.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const long double BOSS_NUMBER_BY_DH[] = {
    GAME_BOSS_NUMBER_DH0, GAME_BOSS_NUMBER_DH1, GAME_BOSS_NUMBER_DH2,
    GAME_BOSS_NUMBER_DH3, GAME_BOSS_NUMBER_DH4, GAME_BOSS_NUMBER_DH5
};

static void set_validation_message(char *message, size_t message_size, const char *text)
{
    if (message && message_size > 0) {
        snprintf(message, message_size, "%s", text);
    }
}

static int is_finite_nonnegative(double value)
{
    return isfinite(value) && value >= 0.0;
}

static int is_finite_nonnegative_ld(long double value)
{
    return isfinite(value) && value >= 0.0L;
}

static long double select_wave(long double wave, long double mid_wave, WaveReference reference)
{
    return reference == WAVE_REFERENCE_PRECISE ? mid_wave : wave;
}

void reset_season_inputs(SeasonInputs *inputs)
{
    if (!inputs) {
        return;
    }
    memset(inputs, 0, sizeof(*inputs));
    inputs->owned_days = GAME_SEASONAL_CYCLE_DAYS;
    inputs->ic_period_days = GAME_IC_PROGRESSION_DEFAULT_PERIOD_DAYS;
    inputs->seasonal_gold_mode = SEASONAL_GOLD_AUTO;
    inputs->wave_reference = WAVE_REFERENCE_SHEET;
}

int season_inputs_equal(const SeasonInputs *left, const SeasonInputs *right)
{
    if (!left || !right) {
        return 0;
    }
    return left->closed_hours == right->closed_hours
        && left->dragon_hm_hours == right->dragon_hm_hours
        && left->tab_hours == right->tab_hours
        && left->skips == right->skips
        && left->kill_seconds == right->kill_seconds
        && left->world1_complete == right->world1_complete
        && left->wheel == right->wheel
        && left->whip == right->whip
        && left->fab_hours == right->fab_hours
        && left->owned_days == right->owned_days
        && left->custom_golden_tree_hours == right->custom_golden_tree_hours
        && left->golden_tree_hours == right->golden_tree_hours
        && left->seasonal_gold_mode == right->seasonal_gold_mode
        && left->seasonal_gold_per_tick == right->seasonal_gold_per_tick
        && left->wave_reference == right->wave_reference
        && left->uc_planner_hours == right->uc_planner_hours
        && left->uc_to_use == right->uc_to_use
        && left->ic_period_days == right->ic_period_days
        && left->unused_uc == right->unused_uc;
}

int validate_season_inputs(const SeasonInputs *inputs, char *message, size_t message_size)
{
    if (!inputs) {
        set_validation_message(message, message_size, "Invalid season input state.");
        return 0;
    }
    if (!is_finite_nonnegative(inputs->closed_hours) || !is_finite_nonnegative(inputs->dragon_hm_hours)
        || !is_finite_nonnegative(inputs->tab_hours) || !is_finite_nonnegative(inputs->kill_seconds)
        || !is_finite_nonnegative(inputs->fab_hours) || !is_finite_nonnegative(inputs->golden_tree_hours)
        || !is_finite_nonnegative(inputs->seasonal_gold_per_tick)
        || !is_finite_nonnegative(inputs->uc_planner_hours) || !is_finite_nonnegative(inputs->uc_to_use)
        || !is_finite_nonnegative(inputs->unused_uc)) {
        set_validation_message(message, message_size, "Season inputs must be finite and non-negative.");
        return 0;
    }
    if (inputs->skips < 0) {
        set_validation_message(message, message_size, "Skips cannot be negative.");
        return 0;
    }
    if (inputs->closed_hours + inputs->dragon_hm_hours > (double)GAME_SEASON_HOURS) {
        set_validation_message(message, message_size, "Closed and Dragon/Hell Mode hours cannot exceed one season.");
        return 0;
    }
    if (inputs->owned_days < 1 || inputs->owned_days > GAME_SEASONAL_CYCLE_DAYS) {
        set_validation_message(message, message_size, "Owned seasonal-colony days must be between 1 and 10.");
        return 0;
    }
    if (inputs->seasonal_gold_mode != SEASONAL_GOLD_AUTO && inputs->seasonal_gold_mode != SEASONAL_GOLD_MANUAL) {
        set_validation_message(message, message_size, "Invalid seasonal-colony gold mode.");
        return 0;
    }
    if (inputs->wave_reference != WAVE_REFERENCE_SHEET && inputs->wave_reference != WAVE_REFERENCE_PRECISE) {
        set_validation_message(message, message_size, "Invalid wave reference.");
        return 0;
    }
    if ((inputs->world1_complete != 0 && inputs->world1_complete != 1)
        || (inputs->wheel != 0 && inputs->wheel != 1) || (inputs->whip != 0 && inputs->whip != 1)
        || (inputs->custom_golden_tree_hours != 0 && inputs->custom_golden_tree_hours != 1)) {
        set_validation_message(message, message_size, "Toggle values must be enabled or disabled.");
        return 0;
    }
    if (message && message_size > 0) {
        message[0] = '\0';
    }
    return 1;
}

void calculate_ic_progression(long double wave, long double ic_level, long double pace,
    long double uc_per_season, double period_days, double unused_uc, IcProgression *result)
{
    const long double uc_per_level = 1.0L / GAME_IC_LEVELS_PER_UC;
    int index;

    if (!result) {
        return;
    }
    memset(result, 0, sizeof(*result));
    if (!isfinite(wave) || wave <= 0.0L || !is_finite_nonnegative_ld(ic_level)
        || !isfinite(pace) || pace <= 0.0L || !is_finite_nonnegative_ld(uc_per_season)
        || !isfinite(period_days) || period_days <= 0.0 || period_days > GAME_IC_PROGRESSION_MAX_PERIOD_DAYS
        || !is_finite_nonnegative(unused_uc)) {
        return;
    }
    result->waves_per_period = (long double)period_days * pace / GAME_SEASON_DAYS;
    result->uc_per_period = uc_per_season * (long double)period_days / GAME_SEASON_DAYS;
    result->max_ic_ratio = uc_per_season / (uc_per_level * pace);
    result->row_count = GAME_IC_PROGRESSION_ROWS;
    for (index = 0; index < result->row_count; ++index) {
        IcProgressionRow *row = &result->rows[index];
        row->period = index;
        row->day = (long double)index * (long double)period_days;
        if (index == 0) {
            row->level = ic_level + (long double)unused_uc / uc_per_level;
            row->wave = wave;
        } else {
            row->level = result->rows[index - 1].level + result->uc_per_period / uc_per_level;
            row->wave = result->rows[index - 1].wave + result->waves_per_period;
        }
        row->ratio = row->level / row->wave;
        if (index > 0 && row->ratio != 0.0L) {
            row->has_change = 1;
            row->change = (row->ratio - result->rows[index - 1].ratio) / row->ratio;
        }
    }
    result->is_valid = isfinite(result->max_ic_ratio)
        && isfinite(result->rows[result->row_count - 1].ratio);
}

static void season_analysis_core(const SeasonInputs *inputs, long double wave,
    long double ic_level, int dh_level, long double rwph, long double band_skip,
    long double game_speed, int has_gpw, long double gpw_average, long double gpw_minimum,
    long double gpw_maximum, const SeasonModelParameters *parameters, SeasonAnalysis *result);

void calculate_season_analysis(const SeasonInputs *inputs, long double wave, long double ic_level,
    int dh_level, long double rwph, long double band_skip, long double game_speed,
    long double gpw_average, long double gpw_minimum, long double gpw_maximum,
    SeasonAnalysis *result)
{
    season_analysis_core(inputs, wave, ic_level, dh_level, rwph, band_skip,
        game_speed, 1, gpw_average, gpw_minimum, gpw_maximum, NULL, result);
}

void calculate_season_analysis_without_gpw(const SeasonInputs *inputs, long double wave,
    long double ic_level, int dh_level, long double rwph, long double band_skip,
    long double game_speed, SeasonAnalysis *result)
{
    season_analysis_core(inputs, wave, ic_level, dh_level, rwph, band_skip,
        game_speed, 0, 0.0L, 0.0L, 0.0L, NULL, result);
}

void calculate_season_analysis_with_parameters(const SeasonInputs *inputs, long double wave,
    long double ic_level, int dh_level, long double rwph, long double band_skip,
    long double game_speed, long double gpw_average, long double gpw_minimum,
    long double gpw_maximum, const SeasonModelParameters *parameters, SeasonAnalysis *result)
{
    season_analysis_core(inputs, wave, ic_level, dh_level, rwph, band_skip,
        game_speed, 1, gpw_average, gpw_minimum, gpw_maximum, parameters, result);
}

static void season_analysis_core(const SeasonInputs *inputs, long double wave,
    long double ic_level, int dh_level, long double rwph, long double band_skip,
    long double game_speed, int has_gpw, long double gpw_average, long double gpw_minimum,
    long double gpw_maximum, const SeasonModelParameters *parameters, SeasonAnalysis *result)
{
    const SeasonModelParameters defaults = {
        GAME_W1_GOLD_PER_CYCLE,
        GAME_IC_CYCLE_FACTOR,
        0
    };
    const SeasonModelParameters *model = parameters ? parameters : &defaults;
    long double available_hours;
    long double ic_ratio;
    long double k;
    long double extra;
    long double levels_per_kill = GAME_UC_PER_KILL * GAME_IC_LEVELS_PER_UC;
    long double reference_wave;
    long double gab_waves;
    long double tab_hours;
    long double cycle_gold;
    long double cooldown;
    long double whip_factor;
    long double base_rate;
    long double seasonal_gold_per_tick;
    long double total_income;
    long double ic_hours_source;

    if (!result) {
        return;
    }
    memset(result, 0, sizeof(*result));
    if (!validate_season_inputs(inputs, result->validation_message, sizeof(result->validation_message))) {
        return;
    }
    if (!isfinite(model->world1_gold_per_cycle) || model->world1_gold_per_cycle < 0.0L
        || !isfinite(model->ic_cycle_factor) || model->ic_cycle_factor <= 0.0L
        || (model->ic_hours_include_ic_farming != 0 && model->ic_hours_include_ic_farming != 1)) {
        set_validation_message(result->validation_message, sizeof(result->validation_message),
            "Invalid season model parameters.");
        return;
    }
    if (!is_finite_nonnegative_ld(wave) || wave <= 0.0L || !is_finite_nonnegative_ld(ic_level)
        || dh_level < 0 || dh_level > 5 || !isfinite(rwph) || rwph <= 0.0L
        || !isfinite(band_skip)
        || (band_skip != 0.0L && band_skip != GAME_ORC_BAND_SKIP
            && band_skip != GAME_FMB_BAND_SKIP
            && band_skip != GAME_ORC_BAND_SKIP + GAME_FMB_BAND_SKIP)
        || !isfinite(game_speed) || game_speed <= 0.0L
        || !is_finite_nonnegative_ld(gpw_average) || !is_finite_nonnegative_ld(gpw_minimum)
        || !is_finite_nonnegative_ld(gpw_maximum)) {
        set_validation_message(result->validation_message, sizeof(result->validation_message),
            "Wave, pace, speed, or GPW data is outside the valid range.");
        return;
    }
    if (gpw_minimum > gpw_average || gpw_average > gpw_maximum) {
        set_validation_message(result->validation_message, sizeof(result->validation_message),
            "GPW minimum, average, and maximum are inconsistent.");
        return;
    }
    available_hours = GAME_SEASON_HOURS - inputs->closed_hours - inputs->dragon_hm_hours;
    ic_ratio = ic_level / wave;
    k = inputs->kill_seconds > 0.0 && ic_level > 0.0L
        ? (ic_ratio / levels_per_kill) * (long double)inputs->kill_seconds / GAME_SECONDS_PER_HOUR
        : 0.0L;
    extra = (long double)inputs->skips * (GAME_SKIP_SIZE - ((long double)dh_level + 1.0L))
        + rwph * band_skip * (long double)inputs->tab_hours;
    result->pace = (available_hours * rwph * ((long double)dh_level + 1.0L) + extra)
        / (1.0L + k * rwph * ((long double)dh_level + 1.0L));
    result->ic_hours = k * result->pace;
    result->uptime_hours = available_hours - result->ic_hours;
    result->game_open_hours = GAME_SEASON_HOURS - inputs->closed_hours;
    result->wasted_seconds = GAME_VICTORY_ANIMATION_SECONDS * rwph * result->uptime_hours;
    result->wasted_hours = result->wasted_seconds / GAME_SECONDS_PER_HOUR;
    result->mid_wave = wave + result->pace / 2.0L;
    result->waves_fought = rwph * result->uptime_hours;
    // the tree only produces during wave hours.
    result->golden_tree_hours = inputs->custom_golden_tree_hours
        ? fminl((long double)inputs->golden_tree_hours, result->uptime_hours)
        : result->uptime_hours;

    if (result->uptime_hours < 0.0L || (long double)inputs->tab_hours > result->uptime_hours
        || (long double)inputs->fab_hours > result->uptime_hours
        || (long double)inputs->skips > result->waves_fought) {
        set_validation_message(result->validation_message, sizeof(result->validation_message),
            "TAB, FAB, and skips must fit within the calculated season pace.");
        return;
    }
    // tab and fab are exclusive modes.
    if ((long double)inputs->tab_hours + (long double)inputs->fab_hours > result->uptime_hours) {
        snprintf(result->validation_message, sizeof(result->validation_message),
            "TAB + FAB hours (%.2f h) cannot exceed the calculated uptime (%.2Lf h): they are exclusive modes.",
            inputs->tab_hours + inputs->fab_hours, result->uptime_hours);
        return;
    }

    reference_wave = select_wave(wave, result->mid_wave, inputs->wave_reference);
    // fab waves give no monster gold and pay no gab fee.
    gab_waves = fmaxl(rwph * (result->uptime_hours - (long double)inputs->fab_hours)
        - (long double)inputs->skips, 0.0L);
    result->gab_waves = gab_waves;
    result->gpw = gpw_average;
    // without gpw samples gab and the total income are not available.
    result->has_gab = has_gpw ? 1 : 0;
    if (has_gpw) {
        result->gab = (gpw_average - GAME_GAB_COST_PER_WAVE) * gab_waves * result->mid_wave
            + (long double)inputs->skips * result->mid_wave
                * (gpw_average * GAME_SKIP_GOLD_MULTIPLIER - GAME_GAB_COST_PER_WAVE);
        result->gab_min = (gpw_minimum - GAME_GAB_COST_PER_WAVE) * gab_waves * result->mid_wave
            + (long double)inputs->skips * result->mid_wave
                * (gpw_minimum * GAME_SKIP_GOLD_MULTIPLIER - GAME_GAB_COST_PER_WAVE);
        result->gab_max = (gpw_maximum - GAME_GAB_COST_PER_WAVE) * gab_waves * result->mid_wave
            + (long double)inputs->skips * result->mid_wave
                * (gpw_maximum * GAME_SKIP_GOLD_MULTIPLIER - GAME_GAB_COST_PER_WAVE);
    }
    tab_hours = fminl(result->uptime_hours, (long double)inputs->tab_hours);
    result->tab = rwph * GAME_GAB_COST_PER_WAVE * reference_wave * tab_hours;
    result->golden_tree = fmaxl(0.0L, rwph / GAME_GOLDEN_TREE_REAL_WAVES * GAME_GOLDEN_TREE_GOLD_PER_WAVE
        * reference_wave * result->golden_tree_hours);

    cycle_gold = GAME_IC_BASE_PER_LEVEL * ic_level
        + (inputs->world1_complete ? model->world1_gold_per_cycle : 0.0L);
    cooldown = inputs->wheel ? GAME_IC_WHEEL_CYCLE_SECONDS : GAME_IC_CYCLE_SECONDS;
    whip_factor = inputs->whip ? GAME_WHIP_FACTOR : 1.0L;
    ic_hours_source = model->ic_hours_include_ic_farming
        ? result->uptime_hours + (long double)inputs->dragon_hm_hours
        : result->game_open_hours;
    result->ic = cycle_gold * ((ic_hours_source - result->wasted_hours) * GAME_SECONDS_PER_HOUR * game_speed
        + result->wasted_seconds) / GAME_IC_CYCLE_SECONDS * model->ic_cycle_factor;

    if (inputs->fab_hours > 0.0) {
        if (result->game_open_hours <= 0.0L) {
            set_validation_message(result->validation_message, sizeof(result->validation_message),
                "FAB requires positive game-open hours.");
            return;
        }
        base_rate = result->ic / (result->game_open_hours * GAME_SECONDS_PER_HOUR);
        result->fab = (cycle_gold * whip_factor * game_speed / cooldown - base_rate)
            * (long double)inputs->fab_hours * GAME_SECONDS_PER_HOUR;
    }

    seasonal_gold_per_tick = inputs->seasonal_gold_mode == SEASONAL_GOLD_AUTO
        ? GAME_SEASONAL_GOLD_PER_TICK_PER_WAVE * reference_wave
        : (long double)inputs->seasonal_gold_per_tick;
    result->seasonal = seasonal_gold_per_tick * GAME_SEASONAL_TICKS_PER_DAY
        * (long double)inputs->owned_days / GAME_SEASONS_PER_SEASONAL_CYCLE;

    result->boss_number = BOSS_NUMBER_BY_DH[dh_level];
    result->uc_per_hour = rwph * GAME_UC_DROP_PROBABILITY * result->boss_number;
    result->uc_per_season = result->uc_per_hour * result->uptime_hours;
    result->uc_needed = result->pace * ic_ratio * (1.0L / GAME_IC_LEVELS_PER_UC);
    result->uc_surplus = result->uc_per_season - result->uc_needed;

    if (inputs->kill_seconds > 0.0) {
        result->has_kill_planning = 1;
        result->maintenance_time_seconds = (result->pace * ic_ratio) / levels_per_kill
            * (long double)inputs->kill_seconds;
        result->time_to_use_seconds = ((long double)inputs->uc_to_use / GAME_UC_PER_KILL)
            * (long double)inputs->kill_seconds;
        result->uc_used = (long double)inputs->uc_planner_hours * GAME_UC_PER_KILL * GAME_SECONDS_PER_HOUR
            / (long double)inputs->kill_seconds;
        result->tab_cost_per_kill = rwph * GAME_GAB_COST_PER_WAVE * wave
            * (long double)inputs->kill_seconds / GAME_SECONDS_PER_HOUR;
        result->daily_gain_of_kill = (levels_per_kill * GAME_IC_BASE_PER_LEVEL)
            * GAME_SECONDS_PER_DAY * game_speed / GAME_IC_CYCLE_SECONDS;
        result->return_point_days = result->daily_gain_of_kill > 0.0L
            ? result->tab_cost_per_kill / result->daily_gain_of_kill
            : 0.0L;
    }

    total_income = result->gab + result->tab + result->golden_tree
        + result->fab + result->ic + result->seasonal;
    result->income_per_season = has_gpw ? total_income : 0.0L;
    if (has_gpw && total_income != 0.0L) {
        result->gab_quota = result->gab / total_income;
        result->tab_quota = result->tab / total_income;
        result->golden_tree_quota = result->golden_tree / total_income;
        result->fab_quota = result->fab / total_income;
        result->ic_quota = result->ic / total_income;
        result->seasonal_quota = result->seasonal / total_income;
    }

    if (!isfinite(result->pace) || !isfinite(result->ic_hours) || !isfinite(result->uptime_hours)
        || !isfinite(result->game_open_hours) || !isfinite(result->wasted_seconds)
        || !isfinite(result->wasted_hours) || !isfinite(result->mid_wave)
        || !isfinite(result->waves_fought) 
        || !isfinite(result->golden_tree_hours)
        || !isfinite(result->gab) || !isfinite(result->gab_min) || !isfinite(result->gab_max)
        || !isfinite(result->tab) || !isfinite(result->golden_tree)
        || !isfinite(result->fab) || !isfinite(result->ic) || !isfinite(result->seasonal)
        || !isfinite(result->income_per_season) || !isfinite(result->uc_per_hour)
        || !isfinite(result->uc_per_season) || !isfinite(result->uc_needed)
        || !isfinite(result->uc_surplus) || !isfinite(result->time_to_use_seconds)
        || !isfinite(result->uc_used) || !isfinite(result->maintenance_time_seconds)
        || !isfinite(result->tab_cost_per_kill) || !isfinite(result->daily_gain_of_kill)
        || !isfinite(result->return_point_days) || !isfinite(result->gab_quota)
        || !isfinite(result->tab_quota) || !isfinite(result->golden_tree_quota)
        || !isfinite(result->fab_quota)
        || !isfinite(result->ic_quota) || !isfinite(result->seasonal_quota)) {
        set_validation_message(result->validation_message, sizeof(result->validation_message),
            "Season results exceed the supported numeric range.");
        return;
    }
    result->is_valid = 1;
}
