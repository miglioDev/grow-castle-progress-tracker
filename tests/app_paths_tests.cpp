#include "app_paths.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

static std::string join(const char* directory, const char* name) {
    char out[APP_PATH_MAX];
    assert(app_paths_join(directory, name, out, sizeof(out)) == 1);
    return out;
}

static std::string parent(const char* path) {
    char out[APP_PATH_MAX];
    assert(app_paths_parent(path, out, sizeof(out)) == 1);
    return out;
}

static void testJoin() {
    assert(join("C:\\Games\\Tracker", "data") == "C:\\Games\\Tracker/data");
    assert(join("C:\\Games\\Tracker\\", "data") == "C:\\Games\\Tracker\\data");
    assert(join("/opt/tracker/", "data") == "/opt/tracker/data");
    assert(join("", "data") == "data");

    char small[8];
    assert(app_paths_join("folder", "file.csv", small, sizeof(small)) == 0);
    assert(small[0] == '\0');
    char exact[12];
    assert(app_paths_join("folder", "file", exact, sizeof(exact)) == 1);
    assert(std::strcmp(exact, "folder/file") == 0);
}

static void testParent() {
    assert(parent("C:\\Games\\Tracker\\GrowCastleProgressTracker.exe") == "C:\\Games\\Tracker");
    assert(parent("C:/Games/Tracker/app.exe") == "C:/Games/Tracker");
    assert(parent("C:\\app.exe") == "C:");
    assert(parent("/app") == "/");
    assert(parent("app.exe") == "");
}

static void testDataFolderNextToExecutable() {
    const std::string directory = app_data_dir();
    const std::string suffix = std::string("/") + APP_DATA_DIR_NAME;
    assert(directory != APP_DATA_DIR_NAME);
    assert(directory.size() > suffix.size());
    assert(directory.compare(directory.size() - suffix.size(), suffix.size(), suffix) == 0);

    char path[APP_PATH_MAX];
    assert(app_data_path("settings.json", path, sizeof(path)) == 1);
    assert(std::string(path) == directory + "/settings.json");
}

static void testOverrideForTests() {
    const std::string default_directory = app_data_dir();
    app_paths_set_data_dir("test_data");
    assert(std::strcmp(app_data_dir(), "test_data") == 0);

    char path[APP_PATH_MAX];
    assert(app_data_path("player_data.csv", path, sizeof(path)) == 1);
    assert(std::strcmp(path, "test_data/player_data.csv") == 0);

    app_paths_set_data_dir(nullptr);
    assert(default_directory == app_data_dir());
}

int main() {
    testJoin();
    testParent();
    testDataFolderNextToExecutable();
    testOverrideForTests();
    std::printf("app_paths_tests: all checks passed\n");
    return 0;
}
