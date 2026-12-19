#include "season_analysis.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

static void assertRelative(long double actual, long double expected)
{
    if (std::fabs(actual - expected) > std::fabs(expected) * 1.0e-9L) {
        std::fprintf(stderr, "Expected %.12Lf, got %.12Lf\n", expected, actual);
    }
    assert(std::fabs(actual - expected) <= std::fabs(expected) * 1.0e-9L);
}

static SeasonInputs makeScenarioAInputs()
{
    SeasonInputs inputs = {};
    reset_season_inputs(&inputs);
    inputs.kill_seconds = 84.0;
    inputs.world1_complete = 1;
    return inputs;
}

static void testScenarioA()
{
    SeasonInputs inputs = makeScenarioAInputs();
    SeasonAnalysis result = {};
    const SeasonModelParameters sheet_parameters = {1384000.0L, 1.016666667L, 1};
    calculate_season_analysis_with_parameters(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 576.0L, 576.0L, &sheet_parameters, &result);

    assert(result.is_valid);
    assertRelative(result.pace, 101097.703000718587L);
    assertRelative(result.ic_hours, 1.061525881508L);
    assertRelative(result.uptime_hours, 118.938474118492L);
    assertRelative(result.wasted_seconds, 40439.081200287435L);
    assertRelative(result.gab, 2548993818641.504125694285L);
    assertRelative(result.golden_tree, 475159204103.377357087990L);
    assertRelative(result.ic, 913779038531.527873726987L);
    assertRelative(result.seasonal, 187200000000.0L);
    assertRelative(result.income_per_season, 4125132061276.409356509261L);
    assertRelative(result.uc_per_hour, 272.0L);
    assertRelative(result.uc_per_season, 32351.264960229948L);
    assertRelative(result.uc_needed, 9098.793270064673L);
    assertRelative(result.return_point_days, 4.361496913580L);
}

static void testScenarioB()
{
    SeasonInputs inputs = makeScenarioAInputs();
    SeasonAnalysis result = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 576.0L, 576.0L, &result);

    assert(result.is_valid);
    assertRelative(result.pace, 101097.703000718587L);
    assertRelative(result.ic_hours, 1.061525881508L);
    assertRelative(result.uptime_hours, 118.938474118492L);
    assertRelative(result.gab, 2548993818641.504125694285L);
    assertRelative(result.golden_tree, 475159204103.377357087990L);
    assertRelative(result.ic, 907578968814.442214348055L);
    assertRelative(result.seasonal, 187200000000.0L);
    assertRelative(result.income_per_season, 4118931991559.323697130329L);
}

static void testScenarioC()
{
    SeasonInputs inputs = makeScenarioAInputs();
    inputs.skips = 1000;
    inputs.tab_hours = 24.0;
    inputs.dragon_hm_hours = 5.0;
    inputs.closed_hours = 2.0;
    inputs.fab_hours = 10.0;
    inputs.wheel = 1;
    inputs.owned_days = 5;

    SeasonAnalysis result = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 576.0L, 576.0L, &result);

    assert(result.is_valid);
    assertRelative(result.pace, 122405.530639046510L);
    assertRelative(result.ic_hours, 1.285258071710L);
    assertRelative(result.uptime_hours, 111.714741928290L);
    assertRelative(result.gab, 3424480879972.576346L);
    assertRelative(result.tab, 1860480000000.0L);
    assertRelative(result.golden_tree, 446300394003.518596526005L);
    assertRelative(result.ic, 894762761890.864772644885L);
    assertRelative(result.fab, 16087540914.405617897026L);
    assertRelative(result.seasonal, 93600000000.0L);
    assertRelative(result.income_per_season, 6735711576781.365334L);
}

// expected values are rounded to the digits shown
static void assertNear(long double actual, long double expected, long double tolerance)
{
    if (std::fabs(actual - expected) > tolerance) {
        std::fprintf(stderr, "Expected %.12Lf +/- %.12Lf, got %.12Lf\n", expected, tolerance, actual);
    }
    assert(std::fabs(actual - expected) <= tolerance);
}

static SeasonInputs makeAcceptanceInputs()
{
    SeasonInputs inputs = {};
    reset_season_inputs(&inputs);
    inputs.kill_seconds = 84.0;
    inputs.world1_complete = 1;
    return inputs;
}

static SeasonAnalysis runAcceptance(const SeasonInputs &inputs)
{
    SeasonAnalysis result = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 576.0L, 576.0L, &result);
    assert(result.is_valid);
    return result;
}

static void testAcceptanceS1()
{
    const SeasonAnalysis r = runAcceptance(makeAcceptanceInputs());
    assertNear(r.pace, 101097.703001L, 5e-7L);
    assertNear(r.ic_hours, 1.0615258815L, 5e-11L);
    assertNear(r.uptime_hours, 118.9384741185L, 5e-11L);
    assertNear(r.wasted_seconds, 40439.0812L, 5e-5L);
    assertNear(r.mid_wave, 1050548.852L, 5e-4L);
    assertNear(r.gab, 2548993818642.0L, 0.5L);
    assertNear(r.golden_tree, 475159204103.0L, 0.5L);
    assertNear(r.ic, 907578968814.0L, 0.5L);
    assertNear(r.seasonal, 187200000000.0L, 0.5L);
    assertNear(r.income_per_season, 4118931991559.0L, 0.5L);
    assertNear(r.uc_per_hour, 272.0L, 1e-9L);
    assertNear(r.uc_per_season, 32351.2650L, 5e-5L);
    assertNear(r.uc_needed, 9098.7933L, 5e-5L);
    assertNear(r.uc_surplus, 23252.4717L, 5e-5L);
    assertNear(r.maintenance_time_seconds, 3821.4932L, 5e-5L);
    assertNear(r.return_point_days, 4.361497L, 5e-7L);
}

static void testAcceptanceS1PlannerValues()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.uc_to_use = 2200.0;
    inputs.uc_planner_hours = 1.0;
    const SeasonAnalysis r = runAcceptance(inputs);
    assertNear(r.time_to_use_seconds, 924.0L, 1e-9L);
    assertNear(r.uc_used, 8571.4286L, 5e-5L);
}

static void testAcceptanceS2()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.skips = 1000;
    const SeasonAnalysis r = runAcceptance(inputs);
    assertNear(r.pace, 125876.551775L, 5e-7L);
    assertNear(r.uptime_hours, 118.6782962064L, 5e-11L);
    assertNear(r.gab_waves, 19175.3104L, 5e-5L);
    assertNear(r.gab, 3797918046342.0L, 0.5L);
    assertNear(r.income_per_season, 5366931479507.0L, 0.5L);
}

static void testAcceptanceS3()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.fab_hours = 24.0;
    inputs.wheel = 1;
    inputs.whip = 1;
    const SeasonAnalysis r = runAcceptance(inputs);
    assertNear(r.gab_waves, 16139.5406L, 5e-5L);
    assertNear(r.gab, 2034645100947.0L, 0.5L);
    assertNear(r.fab, 66654419003.0L, 0.5L);
    assertNear(r.income_per_season, 3671237692868.0L, 0.5L);
}

static void testAcceptanceS4()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.custom_golden_tree_hours = 1;
    inputs.golden_tree_hours = 50.0;
    inputs.tab_hours = 10.0;
    const SeasonAnalysis r = runAcceptance(inputs);
    assertNear(r.pace, 102108.680031L, 5e-7L);
    assertNear(r.golden_tree, 199750000000.0L, 0.5L);
    assertNear(r.tab, 775200000000.0L, 0.5L);
    assertNear(r.gab, 2549992700945.0L, 0.5L);
    assertNear(r.income_per_season, 4619726348337.0L, 0.5L);
}

static void testGoldenTreeHoursCappedAtUptime()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.custom_golden_tree_hours = 1;
    inputs.golden_tree_hours = 120.0;
    const SeasonAnalysis r = runAcceptance(inputs);
    assertRelative(r.golden_tree_hours, r.uptime_hours);
    assertNear(r.golden_tree, 475159204103.0L, 0.5L);
}

static void testTabPlusFabMustFitUptime()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.tab_hours = 60.0;
    inputs.fab_hours = 58.0;
    SeasonAnalysis r = runAcceptance(inputs);

    inputs.fab_hours = 59.0;
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 576.0L, 576.0L, &r);
    assert(!r.is_valid);
    assert(std::strstr(r.validation_message, "TAB + FAB") != nullptr);
}

static void testIcProgression()
{
    const SeasonAnalysis season = runAcceptance(makeAcceptanceInputs());
    IcProgression progression = {};
    calculate_ic_progression(1000000.0L, 9000.0L, season.pace, season.uc_per_season, 25.0, 2200.0,
        &progression);
    assert(progression.is_valid);
    assertNear(progression.max_ic_ratio, 0.032L, 5e-4L);
    assertRelative(progression.max_ic_ratio, season.uc_per_season / (10.0L * season.pace));
    assertRelative(progression.waves_per_period, 5.0L * season.pace);
    assertRelative(progression.uc_per_period, 5.0L * season.uc_per_season);
    assert(progression.row_count == GAME_IC_PROGRESSION_ROWS);
    assertRelative(progression.rows[0].level, 9220.0L);
    assertRelative(progression.rows[0].ratio, 0.00922L);
    assert(!progression.rows[0].has_change);
    const IcProgressionRow &row1 = progression.rows[1];
    assertRelative(row1.level, 9220.0L + progression.uc_per_period / 10.0L);
    assertRelative(row1.wave, 1000000.0L + progression.waves_per_period);
    assert(row1.has_change);
    assertRelative(row1.change, (row1.ratio - progression.rows[0].ratio) / row1.ratio);
    for (int index = 1; index < progression.row_count; ++index) {
        assert(progression.rows[index].ratio > progression.rows[index - 1].ratio);
        assert(progression.rows[index].ratio < progression.max_ic_ratio);
    }

    calculate_ic_progression(1000000.0L, 9000.0L, 0.0L, season.uc_per_season, 25.0, 0.0, &progression);
    assert(!progression.is_valid);

    calculate_ic_progression(1000000.0L, 9000.0L, season.pace, season.uc_per_season,
        GAME_IC_PROGRESSION_MAX_PERIOD_DAYS, 0.0, &progression);
    assert(progression.is_valid);
    calculate_ic_progression(1000000.0L, 9000.0L, season.pace, season.uc_per_season,
        GAME_IC_PROGRESSION_MAX_PERIOD_DAYS + 1.0, 0.0, &progression);
    assert(!progression.is_valid);
    SeasonInputs long_period = makeAcceptanceInputs();
    long_period.ic_period_days = 4000.0;
    char message[256];
    assert(validate_season_inputs(&long_period, message, sizeof(message)));
    assert(runAcceptance(long_period).is_valid);
}

static void testWithoutGpwHidesGabAndTotal()
{
    const SeasonInputs inputs = makeAcceptanceInputs();
    SeasonAnalysis with_gpw = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 576.0L, 576.0L, &with_gpw);
    SeasonAnalysis without_gpw = {};
    calculate_season_analysis_without_gpw(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, &without_gpw);
    assert(with_gpw.is_valid && with_gpw.has_gab);
    assert(without_gpw.is_valid && !without_gpw.has_gab);
    assert(without_gpw.gab == 0.0L && without_gpw.income_per_season == 0.0L);
    assert(without_gpw.gab_quota == 0.0L && without_gpw.ic_quota == 0.0L);
    assert(without_gpw.pace == with_gpw.pace);
    assert(without_gpw.tab == with_gpw.tab && without_gpw.ic == with_gpw.ic);
    assert(without_gpw.fab == with_gpw.fab && without_gpw.seasonal == with_gpw.seasonal);
}

static void testGabWavesClampAtZero()
{
    SeasonInputs inputs = makeAcceptanceInputs();
    inputs.fab_hours = 118.0;
    inputs.skips = 1000;
    const SeasonAnalysis r = runAcceptance(inputs);
    assert(r.gab_waves == 0.0L);
}

static void testOptionalKillPlanningAndValidation()
{
    SeasonInputs inputs = {};
    reset_season_inputs(&inputs);
    SeasonAnalysis result = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.0L,
        2.4L, 576.0L, 576.0L, 576.0L, &result);
    assert(result.is_valid);
    assert(!result.has_kill_planning);

    inputs.tab_hours = 121.0;
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.0L,
        2.4L, 576.0L, 576.0L, 576.0L, &result);
    assert(!result.is_valid);
    assert(result.validation_message[0] != '\0');
}

static void testNegativeSeasonInputsAreRejected()
{
    SeasonInputs inputs = {};
    reset_season_inputs(&inputs);
    char message[128];
    double* numeric_inputs[] = {
        &inputs.closed_hours,
        &inputs.dragon_hm_hours,
        &inputs.tab_hours,
        &inputs.kill_seconds,
        &inputs.fab_hours,
        &inputs.golden_tree_hours,
        &inputs.seasonal_gold_per_tick,
        &inputs.uc_planner_hours,
        &inputs.uc_to_use
    };
    for (size_t index = 0; index < sizeof(numeric_inputs) / sizeof(numeric_inputs[0]); ++index) {
        const double original = *numeric_inputs[index];
        *numeric_inputs[index] = -1.0;
        assert(!validate_season_inputs(&inputs, message, sizeof(message)));
        *numeric_inputs[index] = original;
    }
    inputs.skips = -1;
    assert(!validate_season_inputs(&inputs, message, sizeof(message)));
}

static void testSeasonalModeAndWaveReferences()
{
    SeasonInputs inputs = {};
    reset_season_inputs(&inputs);
    inputs.tab_hours = 10.0;
    inputs.seasonal_gold_mode = SEASONAL_GOLD_MANUAL;
    inputs.seasonal_gold_per_tick = 12345.0;
    inputs.owned_days = 5;

    SeasonAnalysis sheet = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 500.0L, 600.0L, &sheet);
    assert(sheet.is_valid);
    assertRelative(sheet.seasonal, 4444200.0L);
    assert(sheet.gab_min < sheet.gab);
    assert(sheet.gab < sheet.gab_max);

    inputs.wave_reference = WAVE_REFERENCE_PRECISE;
    SeasonAnalysis precise = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 500.0L, 600.0L, &precise);
    assert(precise.is_valid);
    assertRelative(precise.gab, sheet.gab);
    assert(precise.tab > sheet.tab);
    assertRelative(precise.seasonal, sheet.seasonal);

    inputs.seasonal_gold_mode = SEASONAL_GOLD_AUTO;
    inputs.wave_reference = WAVE_REFERENCE_SHEET;
    SeasonAnalysis auto_sheet = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 500.0L, 600.0L, &auto_sheet);
    inputs.wave_reference = WAVE_REFERENCE_PRECISE;
    SeasonAnalysis auto_precise = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L,
        2.4L, 576.0L, 500.0L, 600.0L, &auto_precise);
    assert(auto_sheet.is_valid && auto_precise.is_valid);
    assert(auto_precise.seasonal > auto_sheet.seasonal);
}

static void testFabEquipmentOnlyChangesFabIncome()
{
    SeasonInputs inputs = {};
    reset_season_inputs(&inputs);
    inputs.fab_hours = 1.0;
    SeasonAnalysis base = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.0L,
        2.4L, 576.0L, 576.0L, 576.0L, &base);
    assert(base.is_valid);

    inputs.wheel = 1;
    SeasonAnalysis with_wheel = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.0L,
        2.4L, 576.0L, 576.0L, 576.0L, &with_wheel);
    assert(with_wheel.is_valid);
    assertRelative(with_wheel.ic, base.ic);
    assert(with_wheel.fab > base.fab);

    inputs.whip = 1;
    SeasonAnalysis with_both = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.0L,
        2.4L, 576.0L, 576.0L, 576.0L, &with_both);
    assert(with_both.is_valid);
    assertRelative(with_both.ic, base.ic);
    assert(with_both.fab > with_wheel.fab);
}

int main()
{
    testScenarioA();
    testScenarioB();
    testScenarioC();
    testOptionalKillPlanningAndValidation();
    testNegativeSeasonInputsAreRejected();
    testSeasonalModeAndWaveReferences();
    testFabEquipmentOnlyChangesFabIncome();
    testAcceptanceS1();
    testAcceptanceS1PlannerValues();
    testAcceptanceS2();
    testAcceptanceS3();
    testAcceptanceS4();
    testGabWavesClampAtZero();
    testGoldenTreeHoursCappedAtUptime();
    testTabPlusFabMustFitUptime();
    testIcProgression();
    testWithoutGpwHidesGabAndTotal();
    std::printf("season_analysis_tests: all checks passed\n");
    return 0;
}
