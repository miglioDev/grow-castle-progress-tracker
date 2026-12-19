#include "../include/app_paths.h"

#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static char g_data_dir[APP_PATH_MAX];
static int g_data_dir_ready = 0;

static int is_separator(char character)
{
    return character == '/' || character == '\\';
}

int app_paths_join(const char *directory, const char *name, char *out, size_t out_size)
{
    if (!directory || !name || !out || out_size == 0) {
        return 0;
    }
    size_t directory_length = strlen(directory);
    size_t name_length = strlen(name);
    int needs_separator = directory_length > 0 && !is_separator(directory[directory_length - 1]);
    size_t total = directory_length + (needs_separator ? 1 : 0) + name_length;
    if (total + 1 > out_size) {
        out[0] = '\0';
        return 0;
    }
    memmove(out, directory, directory_length);
    size_t position = directory_length;
    if (needs_separator) {
        out[position++] = '/';
    }
    memmove(out + position, name, name_length);
    out[total] = '\0';
    return 1;
}

int app_paths_parent(const char *path, char *out, size_t out_size)
{
    if (!path || !out || out_size == 0) {
        return 0;
    }
    size_t length = strlen(path);
    size_t cut = 0;
    for (size_t index = length; index > 0; --index) {
        if (is_separator(path[index - 1])) {
            cut = index - 1;
            break;
        }
    }
    // keep the root separator, so the parent of "/app" is "/".
    if (cut == 0 && length > 0 && is_separator(path[0])) {
        cut = 1;
    }
    if (cut + 1 > out_size) {
        out[0] = '\0';
        return 0;
    }
    memmove(out, path, cut);
    out[cut] = '\0';
    return 1;
}

static int read_executable_path(char *out, size_t out_size)
{
#ifdef _WIN32
    DWORD length = GetModuleFileNameA(NULL, out, (DWORD)out_size);
    return length > 0 && length < out_size;
#else
    ssize_t length = readlink("/proc/self/exe", out, out_size - 1);
    if (length <= 0) {
        return 0;
    }
    out[length] = '\0';
    return 1;
#endif
}

static void resolve_data_dir(void)
{
    char executable[APP_PATH_MAX];
    char folder[APP_PATH_MAX];
    if (!read_executable_path(executable, sizeof(executable))
        || !app_paths_parent(executable, folder, sizeof(folder))
        || folder[0] == '\0'
        || !app_paths_join(folder, APP_DATA_DIR_NAME, g_data_dir, sizeof(g_data_dir))) {
        strcpy(g_data_dir, APP_DATA_DIR_NAME);
    }
    g_data_dir_ready = 1;
}

const char *app_data_dir(void)
{
    if (!g_data_dir_ready) {
        resolve_data_dir();
    }
    return g_data_dir;
}

int app_data_path(const char *file_name, char *out, size_t out_size)
{
    return app_paths_join(app_data_dir(), file_name, out, out_size);
}

void app_paths_set_data_dir(const char *directory)
{
    if (!directory) {
        g_data_dir_ready = 0;
        return;
    }
    if (!app_paths_join("", directory, g_data_dir, sizeof(g_data_dir))) {
        strcpy(g_data_dir, APP_DATA_DIR_NAME);
    }
    g_data_dir_ready = 1;
}
