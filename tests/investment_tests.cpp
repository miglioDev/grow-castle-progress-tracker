#include "investment.h"
#include "season_analysis.h"
#include "player_stats.h"

#include <cassert>
#include <cmath>
#include <cstdio>

static void testCostFunction() {
    assert(fabs(cost_function(UNIT_TYPE_CASTLE, 10.0) - 125000.0) < 1e-6);
    assert(fabs(cost_function(UNIT_TYPE_TOWN_ARCHERS, 10.0) - 50000.0) < 1e-6);
    assert(cost_function(UNIT_TYPE_CASTLE, 0.0) == 0.0);
}

// boundary levels are paid at the lower tier.
static void testHeroTieredCostFunction() {
    const double first_tier_cost = 3000.0 * (5001.0 * 5000.0 / 2.0);
    const double second_tier_cost = 4000.0 * (10001.0 * 10000.0 / 2.0 - 5001.0 * 5000.0 / 2.0);

    assert(cost_function(UNIT_TYPE_LEADER, 1.0) == 0.0);
    assert(fabs(cost_function(UNIT_TYPE_LEADER, 5000.0) - 3000.0 * (5000.0 * 4999.0 / 2.0)) < 1e-6);
    assert(fabs(cost_function(UNIT_TYPE_LEADER, 5001.0) - first_tier_cost) < 1e-6);
    assert(fabs(cost_function(UNIT_TYPE_LEADER, 10001.0) - (first_tier_cost + second_tier_cost)) < 1e-6);
    assert(fabs(cost_function(UNIT_TYPE_LEADER, 10002.0)
        - (first_tier_cost + second_tier_cost + 50005000.0)) < 1e-6);
    assert(fabs(cost_function(UNIT_TYPE_CUSTOM_HERO, 5002.0)
        - (first_tier_cost + 20004000.0)) < 1e-6);
}

static void testHeroCostAcceptanceCases() {
    assert(cost_function(UNIT_TYPE_LEADER, 30000.0) - cost_function(UNIT_TYPE_LEADER, 10000.0) == 1999940000000.0);
    assert(cost_function(UNIT_TYPE_LEADER, 500000.0) - cost_function(UNIT_TYPE_LEADER, 200000.0)
        == 524999250000000.0);
    assert(cost_function(UNIT_TYPE_CUSTOM_HERO, 5001.0) - cost_function(UNIT_TYPE_CUSTOM_HERO, 4999.0)
        == 4999.0 * 3000.0 + 5000.0 * 3000.0);
    assert(cost_function(UNIT_TYPE_LEADER, 10000.0) == 187477500000.0);
    assert(cost_function(UNIT_TYPE_CASTLE, 643000.0) == 516811250000000.0);
    assert(cost_function(UNIT_TYPE_TOWN_ARCHERS, 1750000.0) == 1531250000000000.0);
}

static void testInvestmentPercentages() {
    InvestmentMetrics metrics[2] = {};
    metrics[0].investment_gold = 50000.0;
    metrics[1].investment_gold = 200000.0;

    calculate_investment_percentages(metrics, 2);

    assert(fabs(metrics[0].investment_percent - 0.2) < 1e-6);
    assert(fabs(metrics[1].investment_percent - 0.8) < 1e-6);
}

static void testCostToTargetNextPeriod() {
    InvestmentMetrics metrics = calculate_investment_metrics(
        UNIT_TYPE_TOWN_ARCHERS, 10, 0.2, 100, 10.0, 5.0);

    assert(fabs(metrics.investment_gold - 50000.0) < 1e-6);
    assert(fabs(metrics.cost_to_target_now - 150000.0) < 1e-6);
    assert(fabs(metrics.cost_to_target_next_period - 250000.0) < 1e-6);
}

static void testGoldPowerMetrics() {
    GoldPowerInput input = {1000000.0, 102000.0, 2060440000000000.0, 3264975316157.0, 0, 0.0, 0, 0.0};
    GoldPowerMetrics metrics = {};

    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(fabs(metrics.current_power - 1329.31) < 0.01);
    assert(fabs(metrics.power_loss_per_season - (-234.69)) < 0.01);
    assert(fabs(metrics.power_gain - 1.73) < 0.01);
    assert(!metrics.has_power_with_saved_gold);
    assert(!metrics.has_saved_gold_gap);
    assert(!metrics.has_target_power);
    assert(!metrics.has_target_gold_gap);
}

static void testGoldPowerMetricsWithOptionalGold() {
    GoldPowerInput input = {1000000.0, 102000.0, 2060440000000000.0, 3264975316157.0,
        1, 500000000000000.0, 1, 4000000000000000.0};
    GoldPowerMetrics metrics = {};

    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(fabs(metrics.current_power - 1329.31) < 0.01);
    assert(fabs(metrics.power_loss_per_season - (-234.69)) < 0.01);
    assert(fabs(metrics.power_gain - 1.73) < 0.01);
    assert(metrics.has_power_with_saved_gold);
    assert(metrics.has_saved_gold_gap);
    assert(metrics.has_target_power);
    assert(metrics.has_target_gold_gap);
    assert(metrics.power_with_saved_gold > metrics.current_power);
    assert(metrics.target_power > metrics.current_power);
    assert(fabs(metrics.saved_gold_gap - 500000000000000.0) < 0.01);
    assert(fabs(metrics.target_gold_gap - 1939560000000000.0) < 0.01);
}

static void testSeasonGoldPowerMetrics() {
    GoldPowerInput input = {
        1000000.0,
        101097.703000718587,
        2060440000000000.0,
        4118931991559.323697130329,
        0, 0.0, 0, 0.0
    };
    GoldPowerMetrics metrics = {};

    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(fabs(metrics.max_power - 13.1426105616192) < 1e-9);
    assert(fabs(metrics.power_gain - 2.19180144954395) < 1e-9);
    assert(fabs(metrics.max_power_gold_gap - (-2040068953629490.0)) < 1.0);
}

static void testSheetScenarioGoldPowerMetrics() {
    GoldPowerInput input = {
        1000000.0,
        101097.703000718587,
        2060440000000000.0,
        4125132061276.409356509261,
        0, 0.0, 0, 0.0
    };
    GoldPowerMetrics metrics = {};

    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(fabs(metrics.max_power - 13.1623936272084) < 1e-9);
    assert(fabs(metrics.power_gain - 2.19510068386514) < 1e-9);
}

static const UnitTarget kAcceptanceUnits[] = {
    {UNIT_TYPE_TOWN_ARCHERS, 1750000, 0.12},
    {UNIT_TYPE_CASTLE, 643000, 0.04},
    {UNIT_TYPE_CUSTOM_HERO, 10000, 0.03},
    {UNIT_TYPE_CUSTOM_HERO, 0, 0.035},
    {UNIT_TYPE_CUSTOM_HERO, 0, 0.035},
    {UNIT_TYPE_CUSTOM_HERO, 70000, 0.005},
    {UNIT_TYPE_CUSTOM_HERO, 0, 0.01},
};
static const int kAcceptanceUnitCount = (int)(sizeof(kAcceptanceUnits) / sizeof(kAcceptanceUnits[0]));
static const long double kS1Pace = 101097.703000718587L;
static const long double kS1Income = 4118931991559.323697L;

static void assertNearLd(long double actual, long double expected, long double tolerance) {
    if (fabsl(actual - expected) > tolerance) {
        std::fprintf(stderr, "Expected %.6Lf +/- %.6Lf, got %.6Lf\n", expected, tolerance, actual);
    }
    assert(fabsl(actual - expected) <= tolerance);
}

static void testS1RatioCostsUseModelPace() {
    RatioCostTotals totals = {};
    assert(calculate_ratio_cost_totals(kAcceptanceUnits, kAcceptanceUnitCount, 1000000.0L, kS1Pace, &totals));
    assertNearLd(totals.cost_to_target_now, 8187227500000.0L, 0.5L);
    assertNearLd(totals.maintenance_cost, 3796894896173.0L, 0.5L);
}

static void testS1GoldPowerAndDesiredGold() {
    RatioCostTotals totals = {};
    assert(calculate_ratio_cost_totals(kAcceptanceUnits, kAcceptanceUnitCount, 1000000.0L, kS1Pace, &totals));
    GoldPowerInput input = {1000000.0, (double)kS1Pace, 2060440000000000.0, (double)kS1Income,
        0, 0.0, 1, (double)totals.desired_gold};
    GoldPowerMetrics metrics = {};
    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(fabs(metrics.current_power - 1329.316129) < 5e-7);
    assert(fabs(metrics.future_power_without_spending - 1096.419020) < 5e-7);
    assert(fabs(metrics.power_loss_per_season - (-232.897109)) < 5e-7);
    assert(fabs(metrics.power_loss_percent - 0.1752006943) < 5e-11);
    assert(fabs(metrics.max_power - 13.142611) < 5e-7);
    assert(fabs(metrics.power_gain - 2.191801) < 5e-7);
    assert(fabs(metrics.power_gain_percent - 0.0016488188) < 5e-11);
    assert(metrics.has_target_power);
    assert(fabs(metrics.target_power - 11.362708) < 5e-7);
    assert(metrics.target_gold_gap < 0.0);
}

static void testGoldPowerWithSavedTabHours() {
    GoldPowerInput input = {1000000.0, (double)kS1Pace, 2060440000000000.0, (double)kS1Income,
        0, 0.0, 0, 0.0, 1, 10.0, 170.0};
    GoldPowerMetrics metrics = {};
    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(metrics.has_power_with_saved_gold);
    assert(metrics.saved_tab_gold == 775200000000.0);
    assertNearLd(metrics.power_with_saved_gold, (2060440000000000.0L + 775200000000.0L) / 1.55e12L, 1e-9L);
    assertNearLd(metrics.saved_gold_gap, 775200000000.0L, 1.0L);

    input.has_saved_gold = 1;
    input.saved_gold = 500000000000000.0;
    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assertNearLd(metrics.saved_gold_gap, 500775200000000.0L, 1.0L);

    input.rwph = 0.0;
    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_INVALID_SAVED_TAB_HOURS);

    GoldPowerInput none = {1000000.0, (double)kS1Pace, 2060440000000000.0, (double)kS1Income,
        0, 0.0, 0, 0.0, 0, 0.0, 170.0};
    assert(calculate_gold_power_metrics(&none, &metrics) == GOLD_POWER_OK);
    assert(!metrics.has_power_with_saved_gold);
}

static void testGoldPowerWithoutSeasonIncome() {
    GoldPowerInput input = {1000000.0, (double)kS1Pace, 2060440000000000.0, (double)kS1Income,
        1, 500000000000000.0, 1, 4000000000000000.0};
    GoldPowerMetrics with_income = {};
    assert(calculate_gold_power_metrics(&input, &with_income) == GOLD_POWER_OK);
    assert(with_income.has_season_income);

    const long double unavailable[] = {0.0L, -1.0L, NAN};
    for (const long double income : unavailable) {
        input.gold_per_season = income;
        GoldPowerMetrics metrics = {};
        assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
        assert(!metrics.has_season_income);
        assert(metrics.power_gain == 0.0L && metrics.max_power == 0.0L);
        assert(metrics.current_power == with_income.current_power);
        assert(metrics.power_with_saved_gold == with_income.power_with_saved_gold);
        assert(metrics.power_loss_per_season == with_income.power_loss_per_season);
        assert(metrics.power_loss_percent == with_income.power_loss_percent);
        assert(metrics.target_power == with_income.target_power);
    }
}

static void assertScenarioBalance(const SeasonInputs &inputs, long double expected_maintenance,
    long double expected_balance) {
    SeasonAnalysis season = {};
    calculate_season_analysis(&inputs, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L, 2.4L,
        576.0L, 576.0L, 576.0L, &season);
    assert(season.is_valid);
    RatioCostTotals totals = {};
    assert(calculate_ratio_cost_totals(kAcceptanceUnits, kAcceptanceUnitCount, 1000000.0L, season.pace, &totals));
    assertNearLd(totals.maintenance_cost, expected_maintenance, 0.5L);
    assertNearLd(calculate_season_balance(season.income_per_season, totals.maintenance_cost),
        expected_balance, 1.0L);
}

static void testScenarioBalances() {
    SeasonInputs s1 = {};
    reset_season_inputs(&s1);
    s1.kill_seconds = 84.0;
    s1.world1_complete = 1;
    assertScenarioBalance(s1, 3796894896173.0L, 322037095387.0L);

    SeasonInputs s2 = s1;
    s2.skips = 1000;
    assertScenarioBalance(s2, 4783263551031.0L, 583667928475.0L);

    SeasonInputs s3 = s1;
    s3.fab_hours = 24.0;
    s3.wheel = 1;
    s3.whip = 1;
    assertScenarioBalance(s3, 3796894896173.0L, -125657203305.0L);

    SeasonAnalysis season = {};
    calculate_season_analysis(&s3, 1000000.0L, 9000.0L, 4, 170.0L, 0.6L, 2.4L,
        576.0L, 576.0L, 576.0L, &season);
    GoldPowerInput input = {1000000.0, (double)season.pace, 2060440000000000.0,
        (double)season.income_per_season, 0, 0.0, 0, 0.0, 0, 0.0, 0.0};
    GoldPowerMetrics metrics = {};
    assert(calculate_gold_power_metrics(&input, &metrics) == GOLD_POWER_OK);
    assert(fabs(metrics.max_power - 11.714116) < 5e-7);
}

static void testProjectedWaveMatchesWphProjection() {
    const InvestmentMetrics by_wph = calculate_investment_metrics(UNIT_TYPE_TOWN_ARCHERS, 10, 0.2, 100, 10.0, 5.0);
    const InvestmentMetrics by_wave = calculate_investment_metrics_at_wave(UNIT_TYPE_TOWN_ARCHERS, 10, 0.2,
        100.0L, 150.0L);
    assert(fabs(by_wph.cost_to_target_next_period - by_wave.cost_to_target_next_period) < 1e-6);
}

static void testRatioCostTotalsRejectInvalidInput() {
    RatioCostTotals totals = {};
    assert(!calculate_ratio_cost_totals(kAcceptanceUnits, kAcceptanceUnitCount, 0.0L, kS1Pace, &totals));
    assert(!calculate_ratio_cost_totals(kAcceptanceUnits, kAcceptanceUnitCount, 1000000.0L, -1.0L, &totals));
    assert(!calculate_ratio_cost_totals(nullptr, 1, 1000000.0L, kS1Pace, &totals));
}

// gold near 10^18 must keep its units.
static void testCostPrecisionNearOneQuintillion() {
    if (sizeof(long double) <= sizeof(double)) {
        return;
    }
    const long double level = 44721359.0L;
    assert(cost_function(UNIT_TYPE_TOWN_ARCHERS, level) == 999999975403440500.0L);
    assert(cost_function(UNIT_TYPE_TOWN_ARCHERS, level + 1.0L)
        - cost_function(UNIT_TYPE_TOWN_ARCHERS, level) == 44721359500.0L);
}

static void testPlayerValuesFollowSaveRules() {
    Player player = {1000000, 1000, 45000, 100000, 50000, "2026-12-10 10:00:00",
        {0.045f, 0.1f, 0.05f}};
    assert(player_values_follow_save_rules(&player));
    Player zero_wave = player;
    zero_wave.wave = 0;
    assert(!player_values_follow_save_rules(&zero_wave));
    Player zero_level = player;
    zero_level.castle_level = 0;
    assert(!player_values_follow_save_rules(&zero_level));
    Player high_ratio = player;
    high_ratio.recommended_ratios.leader = 10.5f;
    assert(!player_values_follow_save_rules(&high_ratio));
    Player max_ratio = player;
    max_ratio.recommended_ratios.leader = PLAYER_TARGET_RATIO_MAX;
    assert(player_values_follow_save_rules(&max_ratio));
    assert(!player_values_follow_save_rules(NULL));
}

static void testColonyGoldLongDouble() {
    Player player = {};
    player.infinity_castle_level = 1700000000000LL;
    assert(colony_stats_calculation(&player) == 5400.0L * 1700000000000.0L);
}

int main() {
    testCostFunction();
    testCostPrecisionNearOneQuintillion();
    testPlayerValuesFollowSaveRules();
    testColonyGoldLongDouble();
    testHeroTieredCostFunction();
    testHeroCostAcceptanceCases();
    testInvestmentPercentages();
    testCostToTargetNextPeriod();
    testGoldPowerMetrics();
    testGoldPowerMetricsWithOptionalGold();
    testSeasonGoldPowerMetrics();
    testSheetScenarioGoldPowerMetrics();
    testS1RatioCostsUseModelPace();
    testS1GoldPowerAndDesiredGold();
    testGoldPowerWithSavedTabHours();
    testGoldPowerWithoutSeasonIncome();
    testScenarioBalances();
    testProjectedWaveMatchesWphProjection();
    testRatioCostTotalsRejectInvalidInput();
    std::printf("investment_tests: all checks passed\n");
    return 0;
}