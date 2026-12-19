#ifndef APP_PATHS_H
#define APP_PATHS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define APP_PATH_MAX 1024
#define APP_DATA_DIR_NAME "data"

// returns 1 on success, 0 if the result does not fit.
int app_paths_join(const char *directory, const char *name, char *out, size_t out_size);

int app_paths_parent(const char *path, char *out, size_t out_size);

// the data folder next to the executable.
const char *app_data_dir(void);

int app_data_path(const char *file_name, char *out, size_t out_size);

// tests only: null restores the default folder.
void app_paths_set_data_dir(const char *directory);

#ifdef __cplusplus
}
#endif

#endif
