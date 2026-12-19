#ifndef GRAPH_H
#define GRAPH_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char date[32];
    long long wave;
    long long infinity_castle_level;
    // 0 when the row has no unit levels.
    int has_unit_levels;
    long long leader_level;
    long long town_archer_level;
    long long castle_level;
    // level / wave, 0 = absent.
    double leader_target_ratio;
    double town_archer_target_ratio;
    double castle_target_ratio;
} ProgressData;

#ifdef __cplusplus
}
#endif

#endif // GRAPH_H
