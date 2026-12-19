#include "app_paths.h"
#include "file_operations.h"
#include "settings_store.h"
#include "ui_theme_tokens.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

static void resetDataDirectory() {
    std::filesystem::remove_all("data");
    std::filesystem::create_directory("data");
}

static void writeText(const char* path, const std::string& contents) {
    std::ofstream file(path, std::ios::binary);
    assert(file.good());
    file << contents;
    file.close();
    assert(file.good());
}

static std::string readText(const char* path) {
    std::ifstream file(path, std::ios::binary);
    assert(file.good());
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

static Player makePlayer(const char* date, int wave) {
    Player player = {};
    std::snprintf(player.last_update, sizeof(player.last_update), "%s", date);
    player.wave = wave;
    player.infinity_castle_level = wave + 1;
    player.leader_level = wave + 2;
    player.town_archer_level = wave + 3;
    player.castle_level = wave + 4;
    player.recommended_ratios = {0.1f, 0.2f, 0.3f};
    return player;
}

static void testDeleteLastPlayerRecord() {
    resetDataDirectory();
    Player first = makePlayer("2026-08-01 10:00:00", 100);
    Player second = makePlayer("2026-08-02 10:00:00", 200);
    assert(save_player_data(&first) == 1);
    assert(save_player_data(&second) == 1);
    assert(delete_last_player_record() == 1);

    Player loaded = {};
    assert(load_last_player_data(&loaded) == 1);
    assert(loaded.wave == 100);
    assert(std::strcmp(loaded.last_update, "2026-08-01 10:00:00") == 0);

    assert(delete_last_player_record() == 1);
    assert(load_last_player_data(&loaded) == 0);
    assert(delete_last_player_record() == 0);
}

static void testReplaceLastPlayerRecord() {
    resetDataDirectory();
    Player first = makePlayer("2026-08-01 10:00:00", 100);
    Player second = makePlayer("2026-08-02 10:00:00", 200);
    Player original_second = makePlayer("2026-08-02 10:00:00", 200);
    second.recommended_ratios = {0.4f, 0.5f, 0.6f};
    assert(save_player_data(&first) == 1);
    assert(save_player_data(&original_second) == 1);
    assert(replace_last_player_data(&second) == 1);

    Player loaded = {};
    assert(load_last_player_data(&loaded) == 1);
    assert(loaded.wave == 200);
    assert(fabs(loaded.recommended_ratios.leader - 0.4f) < 1e-6f);
    assert(fabs(loaded.recommended_ratios.town_archer - 0.5f) < 1e-6f);
    assert(fabs(loaded.recommended_ratios.castle - 0.6f) < 1e-6f);
}

static void testDeleteOneCustomHero() {
    resetDataDirectory();
    CustomHero heroes[3] = {};
    std::snprintf(heroes[0].name, sizeof(heroes[0].name), "%s", "Alpha");
    std::snprintf(heroes[1].name, sizeof(heroes[1].name), "%s", "Beta");
    std::snprintf(heroes[2].name, sizeof(heroes[2].name), "%s", "Gamma");
    heroes[0].target_ratio = heroes[1].target_ratio = heroes[2].target_ratio = 0.1f;
    heroes[0].level = 10;
    heroes[1].level = 20;
    heroes[2].level = 30;
    assert(save_custom_heroes(heroes, 3) == 1);
    assert(delete_custom_hero(1) == 1);

    CustomHero loaded[3] = {};
    assert(load_custom_heroes(loaded, 3) == 2);
    assert(std::strcmp(loaded[0].name, "Alpha") == 0);
    assert(std::strcmp(loaded[1].name, "Gamma") == 0);
    assert(loaded[1].level == 30);
}

static void testCustomHeroNameValidation() {
    resetDataDirectory();
    CustomHero numeric = {};
    std::snprintf(numeric.name, sizeof(numeric.name), "%s", "007");
    numeric.target_ratio = 0.1f;
    numeric.level = 10;
    assert(save_custom_hero(&numeric) == 1);

    CustomHero padded = {};
    std::snprintf(padded.name, sizeof(padded.name), "%s", "  Alpha  ");
    padded.target_ratio = 0.2f;
    padded.level = 20;
    assert(save_custom_hero(&padded) == 1);

    CustomHero loaded[3] = {};
    assert(load_custom_heroes(loaded, 3) == 2);
    assert(std::strcmp(loaded[0].name, "007") == 0);
    assert(std::strcmp(loaded[1].name, "Alpha") == 0);

    CustomHero invalid = {};
    std::snprintf(invalid.name, sizeof(invalid.name), "%s", "   ");
    invalid.target_ratio = 0.1f;
    invalid.level = 10;
    assert(save_custom_hero(&invalid) == 0);
    std::snprintf(invalid.name, sizeof(invalid.name), "%s", "Alpha,Beta");
    assert(save_custom_hero(&invalid) == 0);
}

static void testCorruptProgressRowsAreIgnored() {
    resetDataDirectory();
    FILE* file = std::fopen("data/history.csv", "w");
    assert(file != NULL);
    std::fprintf(file, "2026-08-01 10:00:00,100,200,300\n");
    std::fprintf(file, "2026-13-01 10:00:00,110,210,310\n");
    std::fprintf(file, "2026-08-02 99:99:99,120,220,320\n");
    std::fprintf(file, "2026-08-03 10:00:00,-1,230,330\n");
    assert(std::fclose(file) == 0);

    ProgressData history[8] = {};
    assert(read_progress_history("data/history.csv", history, 8) == 1);
    assert(get_progress_history_invalid_row_count() == 3);
    assert(history[0].wave == 100);
}

static void testProgressHistoryReadsUnitsAndTargets() {
    resetDataDirectory();
    FILE* file = std::fopen("data/history.csv", "w");
    assert(file != NULL);
    // ic only, full row, no ratios, zero ratio.
    std::fprintf(file, "2026-08-01 10:00:00,100,200,300\n");
    std::fprintf(file, "2026-09-01 10:00:00,2000000,15000,40000,110000,90000,0.030000,0.050000,0.060000\n");
    std::fprintf(file, "2026-09-02 10:00:00,2010000,15100,41000,111000,91000\n");
    std::fprintf(file, "2026-09-03 10:00:00,2020000,15200,42000,112000,92000,0.045000,0.000000,0.045000\n");
    assert(std::fclose(file) == 0);

    ProgressData history[8] = {};
    assert(read_progress_history("data/history.csv", history, 8) == 4);
    assert(get_progress_history_invalid_row_count() == 0);

    assert(history[0].has_unit_levels == 0);
    assert(history[0].leader_target_ratio == 0.0);

    assert(history[1].has_unit_levels == 1);
    assert(history[1].wave == 2000000 && history[1].infinity_castle_level == 15000);
    assert(history[1].leader_level == 40000);
    assert(history[1].town_archer_level == 110000);
    assert(history[1].castle_level == 90000);
    assert(std::fabs(history[1].leader_target_ratio - 0.03) < 1e-12);
    assert(std::fabs(history[1].town_archer_target_ratio - 0.05) < 1e-12);
    assert(std::fabs(history[1].castle_target_ratio - 0.06) < 1e-12);

    assert(history[2].has_unit_levels == 1);
    assert(history[2].castle_level == 91000);
    assert(history[2].castle_target_ratio == 0.0);

    assert(history[3].town_archer_target_ratio == 0.0);
    assert(history[3].leader_target_ratio == history[3].castle_target_ratio);
}

static void testSeasonInputRoundTrip() {
    resetDataDirectory();
    SeasonInputs expected = {};
    reset_season_inputs(&expected);
    expected.closed_hours = 2.5;
    expected.dragon_hm_hours = 4.0;
    expected.tab_hours = 12.0;
    expected.skips = 1000;
    expected.kill_seconds = 84.0;
    expected.world1_complete = 1;
    expected.wheel = 1;
    expected.fab_hours = 8.0;
    expected.owned_days = 5;
    expected.custom_golden_tree_hours = 1;
    expected.golden_tree_hours = 10.0;
    expected.seasonal_gold_mode = SEASONAL_GOLD_MANUAL;
    expected.seasonal_gold_per_tick = 123456.0;
    expected.wave_reference = WAVE_REFERENCE_PRECISE;
    expected.uc_planner_hours = 3.0;
    expected.uc_to_use = 200.0;
    expected.ic_period_days = 30.0;
    expected.unused_uc = 2200.0;
    assert(save_season_inputs(&expected) == 1);

    SeasonInputs loaded = {};
    reset_season_inputs(&loaded);
    assert(load_season_inputs(&loaded) == 1);
    assert(loaded.closed_hours == expected.closed_hours);
    assert(loaded.skips == expected.skips);
    assert(loaded.seasonal_gold_mode == expected.seasonal_gold_mode);
    assert(loaded.wave_reference == expected.wave_reference);
    assert(loaded.uc_to_use == expected.uc_to_use);
    assert(loaded.ic_period_days == expected.ic_period_days);
    assert(loaded.unused_uc == expected.unused_uc);
}

static void testGpwSampleRoundTrip() {
    resetDataDirectory();
    const GpwSample expected[] = {
        {"2026-11-28T10:00:00", 1000000, 576000000},
        {"2026-11-29T11:30:00", 2000000, 1152000000},
        {"2026-11-29T11:30:00", 2000000, 1152000000}
    };
    assert(save_gpw_samples(expected, 3) == 1);
    GpwSample* loaded = nullptr;
    const int count = load_gpw_samples(&loaded);
    assert(count == 3);
    assert(std::strcmp(loaded[0].timestamp, expected[0].timestamp) == 0);
    assert(loaded[1].wave == expected[1].wave);
    assert(loaded[1].gold == expected[1].gold);
    std::free(loaded);
}

static void testDeleteAllGpwSamples() {
    resetDataDirectory();
    PaceInputs pace = {};
    pace.gameSpeed = 2.4;
    assert(save_pace_data(&pace) == 1);
    const GpwSample samples[] = {
        {"2026-11-28T10:00:00", 1000000, 576000000},
        {"2026-11-29T11:30:00", 2000000, 1152000000}
    };
    assert(save_gpw_samples(samples, 2) == 1);

    assert(save_gpw_samples(nullptr, 0) == 1);
    GpwSample* loaded = nullptr;
    assert(load_gpw_samples(&loaded) == 0);
    std::free(loaded);
    PaceInputs loaded_pace = {};
    assert(load_pace_data(&loaded_pace) == 1);
    assert(std::fabs(loaded_pace.gameSpeed - 2.4) < 1e-12);
    assert(readText("data/settings.json.bak").find("576000000") != std::string::npos);
}

static void testDecimalPaceDataRoundTrip() {
    resetDataDirectory();
    PaceInputs expected = {};
    expected.gameSpeed = 2.4;
    assert(save_pace_data(&expected) == 1);
    const std::string previous_settings = readText("data/settings.json");
    expected.gameSpeed = 2.75;
    assert(save_pace_data(&expected) == 1);
    PaceInputs loaded = {};
    assert(load_pace_data(&loaded) == 1);
    assert(std::fabs(loaded.gameSpeed - 2.75) < 1e-12);
    assert(std::filesystem::exists("data/settings.json.bak"));
    assert(readText("data/settings.json.bak") == previous_settings);
    assert(readText("data/settings.json").find("\"schema_version\": 1") != std::string::npos);
}

static void testAppSettingsRoundTripAndDefaults() {
    resetDataDirectory();
    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);

    AppSettings preferences = {};
    assert(load_app_settings(&preferences) == 1);
    assert(preferences.theme == 0);
    assert(preferences.palette == kDefaultPaletteIndex);
    assert(preferences.decimal_separator == 0);
    assert(preferences.decimal_places == 2);
    assert(preferences.font_size == 1);
    assert(preferences.appearance_format == 1);
    assert(preferences.gold_distribution_chart == GOLD_DISTRIBUTION_CHART_BARS);

    preferences.theme = 1;
    preferences.palette = 3;
    preferences.background_red = 0.21f;
    preferences.background_green = 0.32f;
    preferences.background_blue = 0.43f;
    preferences.decimal_separator = 1;
    preferences.thousands_separator = 2;
    preferences.decimal_places = 4;
    preferences.font_size = 2;
    preferences.high_contrast = 1;
    preferences.gold_distribution_chart = GOLD_DISTRIBUTION_CHART_PIE;
    assert(save_app_settings(&preferences) == 1);

    AppSettings loaded = {};
    assert(load_app_settings(&loaded) == 1);
    assert(loaded.theme == preferences.theme);
    assert(loaded.palette == preferences.palette);
    assert(std::fabs(loaded.background_red - preferences.background_red) < 1e-6f);
    assert(std::fabs(loaded.background_green - preferences.background_green) < 1e-6f);
    assert(std::fabs(loaded.background_blue - preferences.background_blue) < 1e-6f);
    assert(loaded.decimal_separator == preferences.decimal_separator);
    assert(loaded.thousands_separator == preferences.thousands_separator);
    assert(loaded.decimal_places == preferences.decimal_places);
    assert(loaded.font_size == preferences.font_size);
    assert(loaded.high_contrast == preferences.high_contrast);
    assert(loaded.gold_distribution_chart == GOLD_DISTRIBUTION_CHART_PIE);
    std::string settings_json = readText("data/settings.json");
    assert(settings_json.find("\"mode\": \"light\"") != std::string::npos);
    assert(settings_json.find("\"palette_id\": \"mocha-latte\"") != std::string::npos);
    assert(settings_json.find("\"text_size\": \"large\"") != std::string::npos);
    assert(settings_json.find("\"gold_distribution_chart\": \"pie\"") != std::string::npos);

    AppSettings invalid_chart = preferences;
    invalid_chart.gold_distribution_chart = GOLD_DISTRIBUTION_CHART_COUNT;
    assert(save_app_settings(&invalid_chart) == 0);
    assert(settings_json.find("\"palette_presets\"") == std::string::npos);
    assert(readText("data/settings.json").find("\"settings\"") != std::string::npos);
}

static void testAppSettingsOptionalAndInvalidValues() {
    resetDataDirectory();
    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    CustomHero hero = {};
    std::snprintf(hero.name, sizeof(hero.name), "%s", "Preserved");
    hero.target_ratio = 0.1f;
    hero.level = 25;
    assert(save_custom_hero(&hero) == 1);

    std::string json_without_preferences = readText("data/settings.json");
    const size_t preferences_start = json_without_preferences.find(",\n  \"settings\": {");
    assert(preferences_start != std::string::npos);
    json_without_preferences.erase(preferences_start);
    json_without_preferences += "}\n";
    writeText("data/settings.json", json_without_preferences);
    assert(initialize_settings_store(error, sizeof(error)) == 1);

    AppSettings loaded = {};
    assert(load_app_settings(&loaded) == 1);
    assert(loaded.theme == 0);
    assert(loaded.decimal_places == 2);
    assert(loaded.font_size == 1);

    assert(save_app_settings(&loaded) == 1);
    loaded.palette = 3;
    assert(save_app_settings(&loaded) == 1);
    std::string json_without_palette = readText("data/settings.json");
    const size_t palette_start = json_without_palette.find("    \"palette_id\": \"mocha-latte\",\n");
    assert(palette_start != std::string::npos);
    json_without_palette.erase(palette_start,
        std::strlen("    \"palette_id\": \"mocha-latte\",\n"));
    writeText("data/settings.json", json_without_palette);
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    assert(load_app_settings(&loaded) == 1);
    assert(loaded.palette == kDefaultPaletteIndex);
    assert(loaded.appearance_format == 1);

    CustomHero preserved[1] = {};
    assert(load_custom_heroes(preserved, 1) == 1);
    assert(std::strcmp(preserved[0].name, "Preserved") == 0);

    AppSettings invalid = loaded;
    invalid.theme = 3;
    assert(save_app_settings(&invalid) == 0);
    invalid = loaded;
    invalid.palette = static_cast<int>(
        sizeof(kUiPaletteDefinitions) / sizeof(kUiPaletteDefinitions[0]));
    assert(save_app_settings(&invalid) == 0);

    loaded.palette = 3;
    assert(save_app_settings(&loaded) == 1);
    std::string invalid_preferences = readText("data/settings.json");
    size_t field = invalid_preferences.find("\"mode\": \"dark\"");
    assert(field != std::string::npos);
    invalid_preferences.replace(field, std::strlen("\"mode\": \"dark\""),
        "\"mode\": \"unknown\"");
    field = invalid_preferences.find("\"palette_id\": \"mocha-latte\"");
    assert(field != std::string::npos);
    invalid_preferences.replace(field, std::strlen("\"palette_id\": \"mocha-latte\""),
        "\"palette_id\": \"unknown\"");
    field = invalid_preferences.find("\"decimal_places\": 2");
    assert(field != std::string::npos);
    invalid_preferences.replace(field, std::strlen("\"decimal_places\": 2"), "\"decimal_places\": -1");
    writeText("data/settings.json", invalid_preferences);

    assert(initialize_settings_store(error, sizeof(error)) == 1);
    assert(load_app_settings(&loaded) == 1);
    assert(loaded.theme == 0);
    assert(loaded.palette == kDefaultPaletteIndex);
    assert(loaded.decimal_places == 2);
    assert(loaded.font_size == 1);
}

static void testFirstStartWithoutData() {
    resetDataDirectory();
    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    assert(error[0] == '\0');
    assert(std::filesystem::exists("data/settings.json"));

    AppSettings preferences = {};
    assert(load_app_settings(&preferences) == 1);
    assert(preferences.theme == 0);
    assert(preferences.palette == kDefaultPaletteIndex);
    assert(preferences.font_size == 1);
    assert(preferences.high_contrast == 0);
    reset_app_settings(&preferences);
    assert(preferences.theme == 0);
    assert(preferences.palette == kDefaultPaletteIndex);
    assert(preferences.font_size == 1);
    assert(preferences.high_contrast == 0);

    PaceInputs pace = {};
    assert(load_pace_data(&pace) == 1);
    PaceInputs expected_pace = {};
    resetPaceInputs(&expected_pace);
    assert(pace.dhLevel == expected_pace.dhLevel);
    assert(pace.gameSpeed == expected_pace.gameSpeed);

    GpwSample* samples = nullptr;
    assert(load_gpw_samples(&samples) == 0);
    assert(samples == nullptr);
    assert(!std::filesystem::exists("data/player_data.csv"));
}

static void testMigrationFromLegacyCsv() {
    resetDataDirectory();
    writeText("data/custom_heroes.csv", "Alpha,0.125000,42\n");
    writeText("data/pace_data.csv", "2,1,0,2.4,0,1,0\n");
    writeText("data/season_data.csv",
        "2.5,4,12,1000,84,1,1,0,8,15,0,1,5,1,10,1,123456,1,3,200\n");
    writeText("data/gpw_samples.csv", "2026-11-28T10:00:00,1000000,576000000\n");
    writeText("data/player_data.csv", "unchanged player csv\n");
    const std::string player_csv = readText("data/player_data.csv");

    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    assert(error[0] == '\0');
    const std::string json = readText("data/settings.json");
    assert(json.find("\"schema_version\": 1") != std::string::npos);
    assert(json.find("rc_waving_per_season") == std::string::npos);
    assert(json.find("buying_tab") == std::string::npos);
    assert(json.find("\"wave_samples\": []") != std::string::npos);
    assert(json.find("\"custom_heroes\"") != std::string::npos);
    assert(json.find("\"pace\"") != std::string::npos);
    assert(json.find("\"season\"") != std::string::npos);
    assert(json.find("\"gpw_samples\"") != std::string::npos);
    assert(std::filesystem::exists("data/custom_heroes.csv"));
    assert(std::filesystem::exists("data/pace_data.csv"));
    assert(std::filesystem::exists("data/season_data.csv"));
    assert(std::filesystem::exists("data/gpw_samples.csv"));
    assert(readText("data/player_data.csv") == player_csv);

    CustomHero hero[2] = {};
    assert(load_custom_heroes(hero, 2) == 1);
    assert(std::strcmp(hero[0].name, "Alpha") == 0);
    assert(hero[0].level == 42);
    PaceInputs pace = {};
    assert(load_pace_data(&pace) == 1);
    assert(pace.dhLevel == 2);
    assert(std::fabs(pace.gameSpeed - 2.4) < 1e-12);
    SeasonInputs season = {};
    assert(load_season_inputs(&season) == 1);
    assert(season.skips == 1000);
    assert(season.seasonal_gold_mode == SEASONAL_GOLD_MANUAL);
    GpwSample* samples = nullptr;
    assert(load_gpw_samples(&samples) == 1);
    assert(samples[0].wave == 1000000);
    std::free(samples);

    writeText("data/custom_heroes.csv", "Changed,0.2,5\n");
    assert(load_custom_heroes(hero, 2) == 1);
    assert(std::strcmp(hero[0].name, "Alpha") == 0);
}

static void testCorruptSettingsDoNotTriggerMigration() {
    resetDataDirectory();
    const std::string corrupt_json = "{\"schema_version\":1,\"pace\":";
    writeText("data/settings.json", corrupt_json);
    writeText("data/pace_data.csv", "2,1,0,2.4,0,0,0\n");

    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 0);
    assert(error[0] != '\0');
    assert(readText("data/settings.json") == corrupt_json);
    assert(!std::filesystem::exists("data/settings.json.bak"));

    resetDataDirectory();
    const std::string unsupported_json =
        "{\"schema_version\":4,\"custom_heroes\":[],\"pace\":{},\"season\":{},\"gpw_samples\":[]}";
    writeText("data/settings.json", unsupported_json);
    assert(initialize_settings_store(error, sizeof(error)) == 0);
    assert(std::string(error).find("Unsupported settings schema version") != std::string::npos);
    assert(readText("data/settings.json") == unsupported_json);
}

static void testDuplicateLegacyHeroesStopMigration() {
    resetDataDirectory();
    const std::string legacy_heroes = "Alpha,0.1,10\nalpha,0.2,20\n";
    writeText("data/custom_heroes.csv", legacy_heroes);

    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 0);
    assert(error[0] != '\0');
    assert(!std::filesystem::exists("data/settings.json"));
    assert(readText("data/custom_heroes.csv") == legacy_heroes);
}

static void testInterruptedMigrationRetriesFromLegacyCsv() {
    resetDataDirectory();
    writeText("data/settings.json.tmp", "{\"schema_version\":");
    writeText("data/custom_heroes.csv", "Retry,0.25,12\n");

    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    assert(std::filesystem::exists("data/settings.json"));
    assert(!std::filesystem::exists("data/settings.json.tmp"));
    CustomHero heroes[2] = {};
    assert(load_custom_heroes(heroes, 2) == 1);
    assert(std::strcmp(heroes[0].name, "Retry") == 0);
    assert(std::filesystem::exists("data/custom_heroes.csv"));
}

static void testSettingsWritesLeavePlayerCsvUnchanged() {
    resetDataDirectory();
    Player player = makePlayer("2026-08-03 10:00:00", 300);
    assert(save_player_data(&player) == 1);
    const std::string original_player_csv = readText("data/player_data.csv");

    CustomHero hero = {};
    std::snprintf(hero.name, sizeof(hero.name), "%s", "Preserved");
    hero.target_ratio = 0.05f;
    hero.level = 10;
    assert(save_custom_hero(&hero) == 1);
    PaceInputs pace = {};
    resetPaceInputs(&pace);
    pace.gameSpeed = 2.5;
    assert(save_pace_data(&pace) == 1);

    assert(readText("data/player_data.csv") == original_player_csv);
}

// other versions and unknown fields are refused, the file is left untouched.
static void testOnlySchemaOneIsAccepted() {
    resetDataDirectory();
    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    const std::string current = readText("data/settings.json");
    const std::string version_one = "\"schema_version\": 1";
    assert(current.find(version_one) != std::string::npos);

    std::string other_version = current;
    other_version.replace(other_version.find(version_one), version_one.size(), "\"schema_version\": 3");
    writeText("data/settings.json", other_version);
    assert(initialize_settings_store(error, sizeof(error)) == 0);
    assert(std::string(error).find("Unsupported settings schema version") != std::string::npos);
    assert(readText("data/settings.json") == other_version);

    std::string unknown_key = current;
    const std::string fab = "\"fab_hours\": ";
    unknown_key.replace(unknown_key.find(fab), fab.size(), "\"buying_tab\": true, \"fab_hours\": ");
    writeText("data/settings.json", unknown_key);
    assert(initialize_settings_store(error, sizeof(error)) == 0);
    assert(readText("data/settings.json") == unknown_key);
}

static void testUnknownChartStyleFallsBackToDefault() {
    resetDataDirectory();
    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    AppSettings preferences = {};
    assert(load_app_settings(&preferences) == 1);
    preferences.gold_distribution_chart = GOLD_DISTRIBUTION_CHART_HISTOGRAM;
    assert(save_app_settings(&preferences) == 1);
    std::string json = readText("data/settings.json");
    assert(json.find("\"gold_distribution_chart\": \"histogram\"") != std::string::npos);

    const std::string histogram = "\"histogram\"";
    json.replace(json.find(histogram), histogram.size(), "\"donut\"");
    writeText("data/settings.json", json);
    AppSettings fallback = {};
    assert(load_app_settings(&fallback) == 1);
    assert(fallback.gold_distribution_chart == GOLD_DISTRIBUTION_CHART_BARS);
}

static void testWaveApiStateRoundTrip() {
    resetDataDirectory();
    Player player = makePlayer("2026-12-09 10:00:00", 3000000);
    assert(save_player_data(&player) == 1);
    const std::string original_player_csv = readText("data/player_data.csv");

    WaveApiSettings api = {};
    reset_wave_api_settings(&api);
    std::snprintf(api.nickname, sizeof(api.nickname), "%s", "a b_c");
    api.has_last_attempt = 1;
    assert(parse_iso8601_utc("2026-12-10T11:04:00Z", &api.last_attempt_at));
    api.last_status = WAVE_API_STATUS_OK;
    api.has_season_window = 1;
    assert(parse_iso8601_utc("2026-12-06T15:00:00Z", &api.season_start));
    assert(parse_iso8601_utc("2026-12-11T14:59:59Z", &api.season_end));
    WaveSample sample = {};
    assert(parse_iso8601_utc("2026-12-09T22:30:56Z", &sample.server_time));
    sample.fetched_at = api.last_attempt_at;
    sample.wave = 3075000;
    std::snprintf(sample.score, sizeof(sample.score), "%s", "12345");
    int added = 0;
    assert(save_wave_api_state(&api, &sample, &added) == 1);
    assert(added == 1);

    api.last_attempt_at += 3600;
    sample.fetched_at += 3600;
    assert(save_wave_api_state(&api, &sample, &added) == 1);
    assert(added == 0);

    WaveSample *samples = nullptr;
    assert(load_wave_samples(&samples) == 1);
    assert(samples[0].wave == 3075000);
    assert(std::strcmp(samples[0].score, "12345") == 0);
    std::free(samples);
    WaveApiSettings loaded = {};
    assert(load_wave_api_settings(&loaded) == 1);
    assert(std::strcmp(loaded.nickname, "a b_c") == 0);
    assert(loaded.last_attempt_at == api.last_attempt_at);
    assert(loaded.season_start == api.season_start && loaded.season_end == api.season_end);
    const std::string json = readText("data/settings.json");
    assert(json.find("\"server_time\": \"2026-12-09T22:30:56Z\"") != std::string::npos);
    assert(json.find("\"source\": \"api\"") != std::string::npos);

    loaded.nickname[0] = '\0';
    assert(save_wave_api_state(&loaded, nullptr, nullptr) == 1);
    assert(load_wave_samples(&samples) == 1);
    std::free(samples);
    assert(clear_wave_samples() == 1);
    assert(load_wave_samples(&samples) == 0);

    assert(readText("data/player_data.csv") == original_player_csv);

    std::snprintf(loaded.nickname, sizeof(loaded.nickname), "%s", "x");
    assert(save_wave_api_state(&loaded, nullptr, nullptr) == 0);
}

static void testEconomyInputsRoundTrip() {
    resetDataDirectory();
    EconomyInputs defaults = {};
    reset_economy_inputs(&defaults);
    assert(defaults.gp_use_calculated_income == 1);
    assert(defaults.gp_pace_source == ECONOMY_PACE_RESULTS);
    assert(defaults.investment_pace_source == ECONOMY_PACE_SEASON_MODEL);
    assert(defaults.projection_days == 5);
    assert(validate_economy_inputs(&defaults) == 1);

    SeasonInputs season = {};
    reset_season_inputs(&season);
    season.world1_complete = 1;
    assert(save_season_inputs(&season) == 1);

    EconomyInputs expected = defaults;
    expected.gp_use_calculated_income = 0;
    expected.gp_pace_source = ECONOMY_PACE_HISTORICAL;
    expected.gp_season_income = 1500000000000LL;
    expected.gp_include_saved_gold = 1;
    expected.gp_saved_gold = 250000000000LL;
    expected.gp_include_saved_tab_hours = 0;
    expected.gp_saved_tab_hours = 12.5;
    expected.gp_use_manual_desired_gold = 1;
    expected.gp_manual_desired_gold = 900000000000000LL;
    expected.investment_pace_source = ECONOMY_PACE_HISTORICAL;
    expected.projection_days = 10;
    expected.observed_use_correction = 1;
    expected.observed_skips_done = 40;
    expected.observed_tab_hours_used = 6.25;
    assert(save_economy_inputs(&expected) == 1);

    EconomyInputs loaded = {};
    reset_economy_inputs(&loaded);
    assert(load_economy_inputs(&loaded) == 1);
    assert(economy_inputs_equal(&loaded, &expected) == 1);
    SeasonInputs loaded_season = {};
    reset_season_inputs(&loaded_season);
    assert(load_season_inputs(&loaded_season) == 1);
    assert(loaded_season.world1_complete == 1);

    const std::string json = readText("data/settings.json");
    assert(json.find("\"economy\"") != std::string::npos);
    assert(json.find("\"pace_source\": \"historical\"") != std::string::npos);
    assert(json.find("\"manual_desired_gold\": 900000000000000") != std::string::npos);
    assert(json.find("\"projection_days\": 10") != std::string::npos);
    assert(json.find("\"world1_complete\": true") != std::string::npos);

    EconomyInputs invalid = expected;
    invalid.projection_days = 0;
    assert(save_economy_inputs(&invalid) == 0);
    invalid = expected;
    invalid.gp_pace_source = ECONOMY_PACE_SEASON_MODEL;
    assert(save_economy_inputs(&invalid) == 0);
    invalid = expected;
    invalid.observed_tab_hours_used = -1.0;
    assert(save_economy_inputs(&invalid) == 0);
    assert(readText("data/settings.json") == json);
}

// a file without this section opens with the defaults.
static void testEconomySectionMissingOrInvalid() {
    resetDataDirectory();
    char error[256] = {};
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    const std::string current = readText("data/settings.json");
    const size_t begin = current.find("  \"economy\": {");
    const size_t end = current.find("  \"settings\": {");
    assert(begin != std::string::npos && end != std::string::npos && begin < end);

    std::string without_economy = current;
    without_economy.erase(begin, end - begin);
    writeText("data/settings.json", without_economy);
    assert(initialize_settings_store(error, sizeof(error)) == 1);
    EconomyInputs loaded = {};
    assert(load_economy_inputs(&loaded) == 1);
    EconomyInputs defaults = {};
    reset_economy_inputs(&defaults);
    assert(economy_inputs_equal(&loaded, &defaults) == 1);

    std::string bad_source = current;
    const std::string season_model = "\"pace_source\": \"season_model\"";
    bad_source.replace(bad_source.find(season_model), season_model.size(), "\"pace_source\": \"weekly\"");
    writeText("data/settings.json", bad_source);
    assert(initialize_settings_store(error, sizeof(error)) == 0);
    assert(std::string(error).find("economy.investment") != std::string::npos);
    assert(readText("data/settings.json") == bad_source);
}

static void testSeasonInputsEqual() {
    SeasonInputs left = {};
    reset_season_inputs(&left);
    SeasonInputs right = left;
    assert(season_inputs_equal(&left, &right) == 1);
    right.world1_complete = 1;
    assert(season_inputs_equal(&left, &right) == 0);
    right = left;
    right.fab_hours = 0.5;
    assert(season_inputs_equal(&left, &right) == 0);
    assert(season_inputs_equal(&left, nullptr) == 0);
}

int main() {
    // never use the data folder next to the executable.
    app_paths_set_data_dir("data");
    testDeleteLastPlayerRecord();
    testReplaceLastPlayerRecord();
    testDeleteOneCustomHero();
    testCustomHeroNameValidation();
    testCorruptProgressRowsAreIgnored();
    testProgressHistoryReadsUnitsAndTargets();
    testSeasonInputRoundTrip();
    testGpwSampleRoundTrip();
    testDeleteAllGpwSamples();
    testDecimalPaceDataRoundTrip();
    testAppSettingsRoundTripAndDefaults();
    testAppSettingsOptionalAndInvalidValues();
    testFirstStartWithoutData();
    testMigrationFromLegacyCsv();
    testCorruptSettingsDoNotTriggerMigration();
    testDuplicateLegacyHeroesStopMigration();
    testInterruptedMigrationRetriesFromLegacyCsv();
    testSettingsWritesLeavePlayerCsvUnchanged();
    testOnlySchemaOneIsAccepted();
    testUnknownChartStyleFallsBackToDefault();
    testWaveApiStateRoundTrip();
    testEconomyInputsRoundTrip();
    testEconomySectionMissingOrInvalid();
    testSeasonInputsEqual();
    std::printf("file_operations_tests: all checks passed\n");
    return 0;
}