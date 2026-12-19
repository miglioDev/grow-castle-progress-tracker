#include "../include/player_stats.h"
#include "../include/game_constants.h"

#include <math.h>

void analyze_player_data(Player *p, float *r_leader, float *r_colony, float *r_ta, float *r_castle)
{
    if (!p || !r_leader || !r_colony || !r_ta || !r_castle || p->wave <= 0) {
        if (r_leader) *r_leader = 0.0f;
        if (r_colony) *r_colony = 0.0f;
        if (r_ta) *r_ta = 0.0f;
        if (r_castle) *r_castle = 0.0f;
        return;
    }
    (*r_leader) = (float)((double)p->leader_level / (double)p->wave);
    (*r_colony) = (float)((double)p->infinity_castle_level / (double)p->wave);
    (*r_ta) = (float)((double)p->town_archer_level / (double)p->wave);
    (*r_castle) = (float)((double)p->castle_level / (double)p->wave);
}

long double colony_stats_calculation(Player *p)
{
    if (!p) {
        return 0.0L;
    }
    return GAME_IC_BASE_PER_LEVEL * (long double)p->infinity_castle_level;
}


static int is_saveable_ratio(float ratio)
{
    return isfinite(ratio) && ratio > 0.0f && ratio <= PLAYER_TARGET_RATIO_MAX;
}

int player_values_follow_save_rules(const Player *p)
{
    if (!p) {
        return 0;
    }
    return p->wave > 0 && p->infinity_castle_level > 0 && p->leader_level > 0
        && p->town_archer_level > 0 && p->castle_level > 0
        && is_saveable_ratio(p->recommended_ratios.leader)
        && is_saveable_ratio(p->recommended_ratios.town_archer)
        && is_saveable_ratio(p->recommended_ratios.castle);
}
