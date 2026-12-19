#ifndef FILE_OPERATIONS_H
#define FILE_OPERATIONS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "player_data.h"
#include "graph.h"
#include "pace_analysis.h"
#include "season_analysis.h"
#include "gpw.h"

// File operation:
// Save current player record (append). Returns 0 on error.
int save_player_data(const Player *p);
int replace_last_player_data(const Player *p);

// Load the last saved player record into p. Returns 1 if loaded, 0 if no data / error.
int load_last_player_data(Player *p);
int delete_last_player_record(void);

// Fills out[] with up to max_entries; returns number of entries read (0 = none / file missing).
int read_progress_history(const char *filename, ProgressData *out, int max_entries);
int get_progress_history_invalid_row_count(void);

int save_custom_hero(const CustomHero *hero);
int load_custom_heroes(CustomHero *heroes, int max_heroes);
int save_custom_heroes(const CustomHero *heroes, int hero_count);
int delete_custom_hero(int hero_index);
int save_pace_data(const PaceInputs *inputs);
int load_pace_data(PaceInputs *inputs);
int save_season_inputs(const SeasonInputs *inputs);
int load_season_inputs(SeasonInputs *inputs);
int save_gpw_samples(const GpwSample *samples, int sample_count);
// allocates samples_out, returns -1 on error.
int load_gpw_samples(GpwSample **samples_out);

#ifdef __cplusplus
}
#endif

#endif



