#include <stddef.h>
#include "../include/upgrading.h"
#include "../include/game_constants.h"

static const UnitCostParameters UNIT_COST_MODELS[] = {
    {1250.0L, 0.0L, 0.0L}, /* Castle: cumulative cost = 1250 * level^2. */
    {500.0L, 0.0L, 0.0L},  /* TA: same as upgrade formula. */
    {1250.0L, 0.0L, 0.0L}, // ic
    {0.0L, 0.0L, 0.0L},    /* Leader/Hero/Tower: uses tiered cumulative cost */
    {0.0L, 0.0L, 0.0L}     /* Custom Hero */
};

static long double triangular_number(long double level)
{
    return level * (level - 1.0L) / 2.0L;
}

// boundary levels are still paid at the lower tier.
// known limit: below level 1500 the game is cheaper.
static long double hero_cumulative_cost(long double level)
{
    const long double tier1_end = (long double)GAME_HERO_TIER1_LAST_START_LEVEL + 1.0L;
    const long double tier2_end = (long double)GAME_HERO_TIER2_LAST_START_LEVEL + 1.0L;
    long double cost = 0.0L;

    if (level > 0.0L) {
        const long double first_tier_end = level < tier1_end ? level : tier1_end;
        cost += (long double)GAME_HERO_TIER1_GOLD * triangular_number(first_tier_end);
    }
    if (level > tier1_end) {
        const long double second_tier_end = level < tier2_end ? level : tier2_end;
        cost += (long double)GAME_HERO_TIER2_GOLD * (triangular_number(second_tier_end) - triangular_number(tier1_end));
    }
    if (level > tier2_end) {
        cost += (long double)GAME_HERO_TIER3_GOLD * (triangular_number(level) - triangular_number(tier2_end));
    }

    return cost;
}

const UnitCostParameters *get_unit_cost_parameters(UnitType unit_type)
{
    if (unit_type < UNIT_TYPE_CASTLE || unit_type > UNIT_TYPE_CUSTOM_HERO) {
        return NULL;
    }
    return &UNIT_COST_MODELS[unit_type];
}

long double cost_function(UnitType unit_type, long double level)
{
    const UnitCostParameters *parameters = get_unit_cost_parameters(unit_type);
    if (!parameters || level <= 0.0L) {
        return 0.0L;
    }
    if (unit_type == UNIT_TYPE_LEADER || unit_type == UNIT_TYPE_CUSTOM_HERO) {
        return hero_cumulative_cost(level);
    }
    return parameters->quadratic * level * level + parameters->linear * level + parameters->constant;
}


