#include "../include/settings_store.h"
#include "../include/app_paths.h"
#include "../include/ui_theme_tokens.h"

#include "../include/file_operations.h"
#include "../include/json_parser.h"
#include "../include/wave_api.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

using gcpt_json::JsonParser;
using gcpt_json::JsonType;
using gcpt_json::JsonValue;

const char *kSettingsFileName = "settings.json";
const char *kSettingsTemporaryFileName = "settings.json.tmp";
const char *kSettingsBackupFileName = "settings.json.bak";
const char *kSettingsBackupTemporaryFileName = "settings.json.bak.tmp";

std::string data_file(const char *name)
{
    char path[APP_PATH_MAX];
    return app_data_path(name, path, sizeof(path)) ? std::string(path) : std::string();
}
const size_t kMaximumSettingsSize = 16 * 1024 * 1024;
const int kSchemaVersion = 1;

const long long kDefaultGoldPowerSeasonIncome = 1;
const int kDefaultProjectionDays = 5;

struct Settings {
    std::vector<CustomHero> custom_heroes;
    PaceInputs pace;
    SeasonInputs season;
    std::vector<GpwSample> gpw_samples;
    WaveApiSettings api;
    std::vector<WaveSample> wave_samples;
    AppSettings preferences;
    EconomyInputs economy;
};

std::string trim(std::string value)
{
    size_t begin = 0;
    while (begin < value.size() && (value[begin] == ' ' || value[begin] == '\t')) {
        ++begin;
    }
    size_t end = value.size();
    while (end > begin && (value[end - 1] == ' ' || value[end - 1] == '\t')) {
        --end;
    }
    return value.substr(begin, end - begin);
}

bool valid_hero_name(const char *name)
{
    if (!name) {
        return false;
    }
    size_t length = 0;
    while (length < 64 && name[length] != '\0') {
        ++length;
    }
    if (length == 0 || length >= 64) {
        return false;
    }
    bool non_space = false;
    for (size_t index = 0; index < length; ++index) {
        const unsigned char character = static_cast<unsigned char>(name[index]);
        if (character == ',' || character == '\r' || character == '\n') {
            return false;
        }
        if (character != ' ' && character != '\t') {
            non_space = true;
        }
    }
    return non_space;
}

void normalize_hero_name(CustomHero &hero)
{
    size_t length = 0;
    while (length < sizeof(hero.name) && hero.name[length] != '\0') {
        ++length;
    }
    if (length == sizeof(hero.name)) {
        return;
    }
    const std::string normalized = trim(std::string(hero.name, length));
    std::memset(hero.name, 0, sizeof(hero.name));
    std::memcpy(hero.name, normalized.c_str(), std::min(normalized.size(), sizeof(hero.name) - 1));
}

bool same_hero_name(const char *left, const char *right)
{
    for (size_t index = 0; left[index] && right[index]; ++index) {
        const unsigned char left_character = static_cast<unsigned char>(left[index]);
        const unsigned char right_character = static_cast<unsigned char>(right[index]);
        if (std::tolower(left_character) != std::tolower(right_character)) {
            return false;
        }
        if (left[index + 1] == '\0' || right[index + 1] == '\0') {
            return left[index + 1] == right[index + 1];
        }
    }
    return left[0] == '\0' && right[0] == '\0';
}

bool valid_timestamp(const char *timestamp)
{
    if (!timestamp || std::strlen(timestamp) != 19
        || timestamp[4] != '-' || timestamp[7] != '-' || timestamp[10] != 'T'
        || timestamp[13] != ':' || timestamp[16] != ':') {
        return false;
    }
    for (int index = 0; index < 19; ++index) {
        if (index != 4 && index != 7 && index != 10 && index != 13 && index != 16
            && (timestamp[index] < '0' || timestamp[index] > '9')) {
            return false;
        }
    }
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    if (std::sscanf(timestamp, "%4d-%2d-%2dT%2d:%2d:%2d",
        &year, &month, &day, &hour, &minute, &second) != 6
        || year < 1 || month < 1 || month > 12 || day < 1
        || hour > 23 || minute > 59 || second > 59) {
        return false;
    }
    const bool leap_year = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    const int days_in_month[] = {
        31, month == 2 && leap_year ? 29 : 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };
    return day <= days_in_month[month - 1];
}

void initialize_defaults(Settings &settings)
{
    settings.custom_heroes.clear();
    resetPaceInputs(&settings.pace);
    reset_season_inputs(&settings.season);
    settings.gpw_samples.clear();
    reset_wave_api_settings(&settings.api);
    settings.wave_samples.clear();
    reset_economy_inputs(&settings.economy);
    settings.preferences = {
        0, kDefaultPaletteIndex, 0.055f, 0.070f, 0.105f, 0, 1, 2, 1, 0, 1,
        GOLD_DISTRIBUTION_CHART_BARS
    };
}

size_t ui_palette_count()
{
    return sizeof(kUiPaletteDefinitions) / sizeof(kUiPaletteDefinitions[0]);
}

int palette_index_for_id(const std::string &id)
{
    for (size_t index = 0; index < ui_palette_count(); ++index) {
        if (id == kUiPaletteDefinitions[index].id) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

bool valid_app_settings(const AppSettings &settings)
{
    const bool valid_mode = settings.theme == 0 || settings.theme == 1;
    const bool valid_format = settings.appearance_format == 1;
    return valid_mode && valid_format
        && settings.palette >= 0
        && settings.palette < static_cast<int>(ui_palette_count())
        && std::isfinite(settings.background_red) && settings.background_red >= 0.0f && settings.background_red <= 1.0f
        && std::isfinite(settings.background_green) && settings.background_green >= 0.0f && settings.background_green <= 1.0f
        && std::isfinite(settings.background_blue) && settings.background_blue >= 0.0f && settings.background_blue <= 1.0f
        && settings.decimal_separator >= 0 && settings.decimal_separator <= 1
        && settings.thousands_separator >= 0 && settings.thousands_separator <= 3
        && !(settings.decimal_separator == 0 && settings.thousands_separator == 2)
        && !(settings.decimal_separator == 1 && settings.thousands_separator == 1)
        && settings.decimal_places >= 0 && settings.decimal_places <= 6
        && settings.font_size >= 0 && settings.font_size <= 2
        && settings.high_contrast >= 0 && settings.high_contrast <= 1
        && settings.gold_distribution_chart >= 0
        && settings.gold_distribution_chart < GOLD_DISTRIBUTION_CHART_COUNT;
}

bool validate_settings(const Settings &settings, std::string &error)
{
    if (!valid_app_settings(settings.preferences)) {
        error = "The application settings contain an invalid value.";
        return false;
    }
    if (settings.custom_heroes.size() > 32) {
        error = "The settings file contains more than 32 custom heroes.";
        return false;
    }
    for (size_t index = 0; index < settings.custom_heroes.size(); ++index) {
        const CustomHero &hero = settings.custom_heroes[index];
        if (!valid_hero_name(hero.name) || !std::isfinite(hero.target_ratio)
            || hero.target_ratio <= 0.0f || hero.target_ratio > 10.0f || hero.level < 1) {
            error = "A custom hero has an invalid name, ratio, or level.";
            return false;
        }
        if (trim(hero.name) != hero.name) {
            error = "Custom hero names must not start or end with whitespace.";
            return false;
        }
        for (size_t previous = 0; previous < index; ++previous) {
            if (same_hero_name(settings.custom_heroes[previous].name, hero.name)) {
                error = "Custom hero names must be unique, ignoring case.";
                return false;
            }
        }
    }
    char validation_message[256] = {};
    if (!validatePaceInputs(&settings.pace, validation_message, sizeof(validation_message))) {
        error = std::string("Invalid pace settings: ") + validation_message;
        return false;
    }
    if (!validate_season_inputs(&settings.season, validation_message, sizeof(validation_message))) {
        error = std::string("Invalid season settings: ") + validation_message;
        return false;
    }
    if (!validate_economy_inputs(&settings.economy)) {
        error = "The economy section contains an invalid value.";
        return false;
    }
    if (settings.gpw_samples.size() > GPW_MAX_SAVED_SAMPLES) {
        error = "The settings file contains too many GPW samples.";
        return false;
    }
    for (const GpwSample &sample : settings.gpw_samples) {
        if (!valid_timestamp(sample.timestamp) || sample.wave <= 0 || sample.gold < 0) {
            error = "A GPW sample has an invalid timestamp, wave, or gold value.";
            return false;
        }
    }
    if (settings.api.nickname[0] != '\0' && !validate_wave_api_nickname(settings.api.nickname)) {
        error = "The API nickname must be 2-40 characters without control characters.";
        return false;
    }
    if (settings.api.has_season_window && settings.api.season_end <= settings.api.season_start) {
        error = "The season window ends before it starts.";
        return false;
    }
    if (settings.wave_samples.size() > WAVE_API_MAX_SAMPLES) {
        error = "The settings file contains too many wave samples.";
        return false;
    }
    for (size_t index = 0; index < settings.wave_samples.size(); ++index) {
        const WaveSample &sample = settings.wave_samples[index];
        if (sample.wave <= 0 || sample.server_time < 0 || sample.fetched_at < 0
            || (index > 0 && sample.server_time <= settings.wave_samples[index - 1].server_time)) {
            error = "Wave samples must have a positive wave and strictly increasing server_time.";
            return false;
        }
    }
    return true;
}

const JsonValue *member(const JsonValue &value, const char *key)
{
    if (value.type != JsonType::Object) {
        return nullptr;
    }
    const auto found = value.object.find(key);
    return found == value.object.end() ? nullptr : &found->second;
}

bool has_exact_keys(const JsonValue &value, const std::vector<std::string> &keys)
{
    if (value.type != JsonType::Object || value.object.size() != keys.size()) {
        return false;
    }
    for (const std::string &key : keys) {
        if (value.object.find(key) == value.object.end()) {
            return false;
        }
    }
    return true;
}

bool has_settings_root_keys(const JsonValue &value)
{
    if (value.type != JsonType::Object) {
        return false;
    }
    const std::vector<std::string> required = {
        "schema_version", "custom_heroes", "pace", "season", "gpw_samples",
        "api", "season_window", "wave_samples"
    };
    std::vector<std::string> allowed = required;
    allowed.push_back("settings");
    allowed.push_back("economy");
    for (const std::string &key : required) {
        if (value.object.find(key) == value.object.end()) {
            return false;
        }
    }
    for (const auto &entry : value.object) {
        if (std::find(allowed.begin(), allowed.end(), entry.first) == allowed.end()) {
            return false;
        }
    }
    return true;
}

bool has_keys_with_optional(const JsonValue &value, const std::vector<std::string> &required,
    const std::vector<std::string> &optional)
{
    if (value.type != JsonType::Object) {
        return false;
    }
    for (const std::string &key : required) {
        if (value.object.find(key) == value.object.end()) {
            return false;
        }
    }
    for (const auto &entry : value.object) {
        if (std::find(required.begin(), required.end(), entry.first) == required.end()
            && std::find(optional.begin(), optional.end(), entry.first) == optional.end()) {
            return false;
        }
    }
    return true;
}

bool get_number(const JsonValue &value, double &output)
{
    if (value.type != JsonType::Number) {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    output = std::strtod(value.text.c_str(), &end);
    return errno != ERANGE && end && *end == '\0' && std::isfinite(output);
}

bool get_integer(const JsonValue &value, long long &output)
{
    if (value.type != JsonType::Number
        || value.text.find_first_of(".eE") != std::string::npos) {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const long long parsed = std::strtoll(value.text.c_str(), &end, 10);
    if (errno == ERANGE || !end || *end != '\0') {
        return false;
    }
    output = parsed;
    return true;
}

bool get_boolean(const JsonValue &value, bool &output)
{
    if (value.type != JsonType::Boolean) {
        return false;
    }
    output = value.boolean;
    return true;
}

bool get_string(const JsonValue &value, std::string &output)
{
    if (value.type != JsonType::String || value.text.find('\0') != std::string::npos) {
        return false;
    }
    output = value.text;
    return true;
}

void parse_app_settings(const JsonValue *value, AppSettings &settings)
{
    if (!value || value->type != JsonType::Object) {
        return;
    }

    long long integer = 0;
    double number = 0.0;
    bool boolean = false;
    std::string text;
    // invalid display preferences keep their default.
    const JsonValue *field = member(*value, "mode");
    if (field && get_string(*field, text)) {
        if (text == "dark") settings.theme = 0;
        else if (text == "light") settings.theme = 1;
    }
    field = member(*value, "palette_id");
    if (field && get_string(*field, text)) {
        const int palette = palette_index_for_id(text);
        if (palette >= 0) {
            settings.palette = palette;
        }
    }
    field = member(*value, "text_size");
    if (field && get_string(*field, text)) {
        if (text == "small") settings.font_size = 0;
        else if (text == "medium") settings.font_size = 1;
        else if (text == "large") settings.font_size = 2;
    }

    field = member(*value, "background_red");
    if (field && get_number(*field, number) && number >= 0.0 && number <= 1.0) {
        settings.background_red = static_cast<float>(number);
    }
    field = member(*value, "background_green");
    if (field && get_number(*field, number) && number >= 0.0 && number <= 1.0) {
        settings.background_green = static_cast<float>(number);
    }
    field = member(*value, "background_blue");
    if (field && get_number(*field, number) && number >= 0.0 && number <= 1.0) {
        settings.background_blue = static_cast<float>(number);
    }
    field = member(*value, "decimal_separator");
    if (field && get_integer(*field, integer) && integer >= 0 && integer <= 1) {
        settings.decimal_separator = static_cast<int>(integer);
    }
    field = member(*value, "thousands_separator");
    if (field && get_integer(*field, integer) && integer >= 0 && integer <= 3) {
        settings.thousands_separator = static_cast<int>(integer);
    }
    field = member(*value, "decimal_places");
    if (field && get_integer(*field, integer) && integer >= 0 && integer <= 6) {
        settings.decimal_places = static_cast<int>(integer);
    }
    field = member(*value, "high_contrast");
    if (field && get_boolean(*field, boolean)) {
        settings.high_contrast = boolean ? 1 : 0;
    }
    field = member(*value, "gold_distribution_chart");
    if (field && get_string(*field, text)) {
        if (text == "bars") settings.gold_distribution_chart = GOLD_DISTRIBUTION_CHART_BARS;
        else if (text == "histogram") settings.gold_distribution_chart = GOLD_DISTRIBUTION_CHART_HISTOGRAM;
        else if (text == "pie") settings.gold_distribution_chart = GOLD_DISTRIBUTION_CHART_PIE;
    }
    if (settings.decimal_separator == 0 && settings.thousands_separator == 2) {
        settings.thousands_separator = 1;
    } else if (settings.decimal_separator == 1 && settings.thousands_separator == 1) {
        settings.thousands_separator = 2;
    }
}

bool parse_chrono(const std::string &value, PaceChrono &output)
{
    if (value == "none") output = PACE_CHRONO_NONE;
    else if (value == "passive") output = PACE_CHRONO_PASSIVE;
    else if (value == "yellow") output = PACE_CHRONO_YELLOW;
    else if (value == "blue") output = PACE_CHRONO_BLUE;
    else return false;
    return true;
}

bool parse_wave_api_sections(const JsonValue &root, Settings &loaded, std::string &error);
bool parse_economy_section(const JsonValue *value, EconomyInputs &economy, std::string &error);

bool parse_settings_json(const std::string &text, Settings &settings, std::string &error)
{
    JsonValue root;
    JsonParser parser(text);
    if (!parser.parse(root, error)) {
        return false;
    }
    const JsonValue *version_field = member(root, "schema_version");
    long long schema_version = 0;
    if (!version_field || !get_integer(*version_field, schema_version)) {
        error = "The settings JSON schema_version must be an integer.";
        return false;
    }
    if (schema_version != kSchemaVersion) {
        error = "Unsupported settings schema version " + std::to_string(schema_version) + ".";
        return false;
    }
    if (!has_settings_root_keys(root)) {
        error = "The settings JSON has missing or unknown top-level fields.";
        return false;
    }

    Settings loaded;
    initialize_defaults(loaded);
    parse_app_settings(member(root, "settings"), loaded.preferences);
    const JsonValue &heroes = *member(root, "custom_heroes");
    if (heroes.type != JsonType::Array || heroes.array.size() > 32) {
        error = "custom_heroes must be an array containing at most 32 entries.";
        return false;
    }
    for (const JsonValue &entry : heroes.array) {
        if (!has_exact_keys(entry, {"name", "target_ratio", "level"})) {
            error = "A custom hero entry has missing or unknown fields.";
            return false;
        }
        std::string name;
        double ratio = 0.0;
        long long level = 0;
        if (!get_string(*member(entry, "name"), name) || name.size() >= sizeof(CustomHero::name)
            || !get_number(*member(entry, "target_ratio"), ratio)
            || ratio <= 0.0 || ratio > 10.0
            || !get_integer(*member(entry, "level"), level)) {
            error = "A custom hero entry contains an invalid value or type.";
            return false;
        }
        CustomHero hero = {};
        std::memcpy(hero.name, name.c_str(), name.size() + 1);
        hero.target_ratio = static_cast<float>(ratio);
        hero.level = level;
        loaded.custom_heroes.push_back(hero);
    }

    const JsonValue &pace = *member(root, "pace");
    if (!has_exact_keys(pace, {"dh_level", "golden_horn", "horn", "game_speed", "chrono", "ob", "mbf"})) {
        error = "The pace section has missing or unknown fields.";
        return false;
    }
    long long integer_value = 0;
    bool boolean_value = false;
    std::string string_value;
    if (!get_integer(*member(pace, "dh_level"), integer_value)
        || integer_value < std::numeric_limits<int>::min() || integer_value > std::numeric_limits<int>::max()) {
        error = "pace.dh_level must be an integer.";
        return false;
    }
    loaded.pace.dhLevel = static_cast<int>(integer_value);
    if (!get_boolean(*member(pace, "golden_horn"), boolean_value)) {
        error = "pace.golden_horn must be a boolean.";
        return false;
    }
    loaded.pace.goldenHorn = boolean_value ? 1 : 0;
    if (!get_boolean(*member(pace, "horn"), boolean_value)) {
        error = "pace.horn must be a boolean.";
        return false;
    }
    loaded.pace.horn = boolean_value ? 1 : 0;
    if (!get_number(*member(pace, "game_speed"), loaded.pace.gameSpeed)
        || !get_string(*member(pace, "chrono"), string_value)
        || !parse_chrono(string_value, loaded.pace.chrono)) {
        error = "pace.game_speed or pace.chrono has an invalid value.";
        return false;
    }
    if (!get_boolean(*member(pace, "ob"), boolean_value)) {
        error = "pace.ob must be a boolean.";
        return false;
    }
    loaded.pace.ob = boolean_value ? 1 : 0;
    if (!get_boolean(*member(pace, "mbf"), boolean_value)) {
        error = "pace.mbf must be a boolean.";
        return false;
    }
    loaded.pace.mbf = boolean_value ? 1 : 0;

    const JsonValue &season = *member(root, "season");
    if (!has_exact_keys(season, {
            "closed_hours", "dragon_hm_hours", "tab_hours", "skips", "kill_seconds",
            "world1_complete", "wheel", "whip", "fab_hours", "owned_days", "custom_golden_tree_hours",
            "golden_tree_hours", "seasonal_gold_mode", "seasonal_gold_per_tick",
            "wave_reference", "uc_planner_hours", "uc_to_use", "ic_period_days", "unused_uc"})) {
        error = "The season section has missing or unknown fields.";
        return false;
    }
    if (!get_number(*member(season, "closed_hours"), loaded.season.closed_hours)
        || !get_number(*member(season, "dragon_hm_hours"), loaded.season.dragon_hm_hours)
        || !get_number(*member(season, "tab_hours"), loaded.season.tab_hours)
        || !get_integer(*member(season, "skips"), loaded.season.skips)
        || !get_number(*member(season, "kill_seconds"), loaded.season.kill_seconds)) {
        error = "The season section has invalid numeric values.";
        return false;
    }
    const char *season_boolean_keys[] = {"world1_complete", "wheel", "whip"};
    int *season_boolean_values[] = {
        &loaded.season.world1_complete, &loaded.season.wheel, &loaded.season.whip
    };
    for (size_t index = 0; index < 3; ++index) {
        if (!get_boolean(*member(season, season_boolean_keys[index]), boolean_value)) {
            error = std::string("season.") + season_boolean_keys[index] + " must be a boolean.";
            return false;
        }
        *season_boolean_values[index] = boolean_value ? 1 : 0;
    }
    if (!get_number(*member(season, "fab_hours"), loaded.season.fab_hours)
        || !get_integer(*member(season, "owned_days"), integer_value)
        || integer_value < std::numeric_limits<int>::min() || integer_value > std::numeric_limits<int>::max()) {
        error = "The season section has invalid numeric values.";
        return false;
    }
    loaded.season.owned_days = static_cast<int>(integer_value);
    if (!get_integer(*member(season, "custom_golden_tree_hours"), integer_value)
        || integer_value < std::numeric_limits<int>::min() || integer_value > std::numeric_limits<int>::max()) {
        error = "season.custom_golden_tree_hours must be an integer.";
        return false;
    }
    loaded.season.custom_golden_tree_hours = static_cast<int>(integer_value);
    if (!get_number(*member(season, "golden_tree_hours"), loaded.season.golden_tree_hours)
        || !get_string(*member(season, "seasonal_gold_mode"), string_value)) {
        error = "The season section has invalid values.";
        return false;
    }
    if (string_value == "auto") loaded.season.seasonal_gold_mode = SEASONAL_GOLD_AUTO;
    else if (string_value == "manual") loaded.season.seasonal_gold_mode = SEASONAL_GOLD_MANUAL;
    else {
        error = "season.seasonal_gold_mode must be auto or manual.";
        return false;
    }
    if (!get_number(*member(season, "seasonal_gold_per_tick"), loaded.season.seasonal_gold_per_tick)
        || !get_string(*member(season, "wave_reference"), string_value)) {
        error = "The season section has invalid values.";
        return false;
    }
    if (string_value == "sheet") loaded.season.wave_reference = WAVE_REFERENCE_SHEET;
    else if (string_value == "precise") loaded.season.wave_reference = WAVE_REFERENCE_PRECISE;
    else {
        error = "season.wave_reference must be sheet or precise.";
        return false;
    }
    if (!get_number(*member(season, "uc_planner_hours"), loaded.season.uc_planner_hours)
        || !get_number(*member(season, "uc_to_use"), loaded.season.uc_to_use)) {
        error = "The season section has invalid numeric values.";
        return false;
    }
    if (!get_number(*member(season, "ic_period_days"), loaded.season.ic_period_days)
        || !get_number(*member(season, "unused_uc"), loaded.season.unused_uc)) {
        error = "season.ic_period_days or season.unused_uc has an invalid value.";
        return false;
    }

    const JsonValue &samples = *member(root, "gpw_samples");
    if (samples.type != JsonType::Array || samples.array.size() > GPW_MAX_SAVED_SAMPLES) {
        error = "gpw_samples must be an array within the supported sample limit.";
        return false;
    }
    for (const JsonValue &entry : samples.array) {
        if (!has_exact_keys(entry, {"timestamp", "wave", "gold"})) {
            error = "A GPW sample has missing or unknown fields.";
            return false;
        }
        std::string timestamp;
        long long wave = 0;
        long long gold = 0;
        if (!get_string(*member(entry, "timestamp"), timestamp)
            || timestamp.size() >= GPW_TIMESTAMP_LENGTH
            || !get_integer(*member(entry, "wave"), wave)
            || !get_integer(*member(entry, "gold"), gold)) {
            error = "A GPW sample contains an invalid value or type.";
            return false;
        }
        GpwSample sample = {};
        std::memcpy(sample.timestamp, timestamp.c_str(), timestamp.size() + 1);
        sample.wave = wave;
        sample.gold = gold;
        loaded.gpw_samples.push_back(sample);
    }

    if (!parse_wave_api_sections(root, loaded, error)
        || !parse_economy_section(member(root, "economy"), loaded.economy, error)) {
        return false;
    }
    if (!validate_settings(loaded, error)) {
        return false;
    }
    settings = std::move(loaded);
    return true;
}

bool parse_utc_field(const JsonValue *field, long long &output)
{
    std::string text;
    return field && get_string(*field, text) && parse_iso8601_utc(text.c_str(), &output);
}

bool parse_wave_api_sections(const JsonValue &root, Settings &loaded, std::string &error)
{
    const JsonValue &api = *member(root, "api");
    if (!has_exact_keys(api, {"nickname", "fetch_on_launch", "last_attempt"})) {
        error = "The api section has missing or unknown fields.";
        return false;
    }
    std::string nickname;
    bool fetch_on_launch = true;
    if (!get_string(*member(api, "nickname"), nickname) || nickname.size() >= sizeof(loaded.api.nickname)
        || !get_boolean(*member(api, "fetch_on_launch"), fetch_on_launch)) {
        error = "api.nickname or api.fetch_on_launch has an invalid value.";
        return false;
    }
    std::memcpy(loaded.api.nickname, nickname.c_str(), nickname.size() + 1);
    loaded.api.fetch_on_launch = fetch_on_launch ? 1 : 0;
    const JsonValue &attempt = *member(api, "last_attempt");
    if (attempt.type != JsonType::Null) {
        std::string status;
        std::string message;
        if (!has_exact_keys(attempt, {"at", "status", "message"})
            || !parse_utc_field(member(attempt, "at"), loaded.api.last_attempt_at)
            || !get_string(*member(attempt, "status"), status)
            || !wave_api_status_from_name(status.c_str(), &loaded.api.last_status)
            || !get_string(*member(attempt, "message"), message)) {
            error = "api.last_attempt has an invalid value.";
            return false;
        }
        std::snprintf(loaded.api.last_message, sizeof(loaded.api.last_message), "%s", message.c_str());
        loaded.api.has_last_attempt = 1;
    }

    const JsonValue &window = *member(root, "season_window");
    if (window.type != JsonType::Null) {
        if (!has_exact_keys(window, {"start", "end"})
            || !parse_utc_field(member(window, "start"), loaded.api.season_start)
            || !parse_utc_field(member(window, "end"), loaded.api.season_end)) {
            error = "season_window has an invalid value.";
            return false;
        }
        loaded.api.has_season_window = 1;
    }

    const JsonValue &samples = *member(root, "wave_samples");
    if (samples.type != JsonType::Array || samples.array.size() > WAVE_API_MAX_SAMPLES) {
        error = "wave_samples must be an array within the supported sample limit.";
        return false;
    }
    for (const JsonValue &entry : samples.array) {
        if (!has_keys_with_optional(entry, {"server_time", "fetched_at", "wave", "score", "source"},
                {"flag", "time_flag"})) {
            error = "A wave sample has missing or unknown fields.";
            return false;
        }
        WaveSample sample = {};
        std::string source;
        const JsonValue &score = *member(entry, "score");
        if (!parse_utc_field(member(entry, "server_time"), sample.server_time)
            || !parse_utc_field(member(entry, "fetched_at"), sample.fetched_at)
            || !get_integer(*member(entry, "wave"), sample.wave)
            || !get_string(*member(entry, "source"), source) || source != "api"
            || (score.type != JsonType::Null
                && (score.type != JsonType::Number || score.text.size() >= sizeof(sample.score)))) {
            error = "A wave sample contains an invalid value or type.";
            return false;
        }
        if (score.type == JsonType::Number) {
            std::memcpy(sample.score, score.text.c_str(), score.text.size() + 1);
        }
        std::string text;
        const JsonValue *flag = member(entry, "flag");
        if (flag) {
            if (!get_string(*flag, text) || text != "anomalous") {
                error = "A wave sample has an invalid flag.";
                return false;
            }
            sample.anomalous = 1;
        }
        const JsonValue *time_flag = member(entry, "time_flag");
        if (time_flag && (!get_string(*time_flag, text)
            || !wave_time_flag_from_name(text.c_str(), &sample.time_flag))) {
            error = "A wave sample has an invalid time_flag.";
            return false;
        }
        loaded.wave_samples.push_back(sample);
    }
    return true;
}

bool parse_pace_source(const std::string &text, int &output)
{
    if (text == "historical") output = ECONOMY_PACE_HISTORICAL;
    else if (text == "pace_results") output = ECONOMY_PACE_RESULTS;
    else if (text == "season_model") output = ECONOMY_PACE_SEASON_MODEL;
    else return false;
    return true;
}

const char *pace_source_name(int source)
{
    return source == ECONOMY_PACE_HISTORICAL ? "historical"
        : source == ECONOMY_PACE_RESULTS ? "pace_results" : "season_model";
}

bool get_flag(const JsonValue &object, const char *key, int &output)
{
    bool value = false;
    if (!get_boolean(*member(object, key), value)) {
        return false;
    }
    output = value ? 1 : 0;
    return true;
}

// a file without this section keeps the defaults.
bool parse_economy_section(const JsonValue *value, EconomyInputs &economy, std::string &error)
{
    if (!value) {
        return true;
    }
    if (!has_exact_keys(*value, {"gold_power", "investment", "observed_season"})) {
        error = "The economy section has missing or unknown fields.";
        return false;
    }
    std::string text;
    long long integer = 0;
    const JsonValue &gold_power = *member(*value, "gold_power");
    if (!has_exact_keys(gold_power, {"use_calculated_income", "pace_source", "season_income",
            "include_saved_gold", "saved_gold", "include_saved_tab_hours", "saved_tab_hours",
            "use_manual_desired_gold", "manual_desired_gold"})
        || !get_flag(gold_power, "use_calculated_income", economy.gp_use_calculated_income)
        || !get_string(*member(gold_power, "pace_source"), text)
        || !parse_pace_source(text, economy.gp_pace_source)
        || !get_integer(*member(gold_power, "season_income"), economy.gp_season_income)
        || !get_flag(gold_power, "include_saved_gold", economy.gp_include_saved_gold)
        || !get_integer(*member(gold_power, "saved_gold"), economy.gp_saved_gold)
        || !get_flag(gold_power, "include_saved_tab_hours", economy.gp_include_saved_tab_hours)
        || !get_number(*member(gold_power, "saved_tab_hours"), economy.gp_saved_tab_hours)
        || !get_flag(gold_power, "use_manual_desired_gold", economy.gp_use_manual_desired_gold)
        || !get_integer(*member(gold_power, "manual_desired_gold"), economy.gp_manual_desired_gold)) {
        error = "economy.gold_power has missing, unknown or invalid fields.";
        return false;
    }
    const JsonValue &investment = *member(*value, "investment");
    if (!has_exact_keys(investment, {"pace_source", "projection_days"})
        || !get_string(*member(investment, "pace_source"), text)
        || !parse_pace_source(text, economy.investment_pace_source)
        || !get_integer(*member(investment, "projection_days"), integer)
        || integer < 1 || integer > std::numeric_limits<int>::max()) {
        error = "economy.investment has missing, unknown or invalid fields.";
        return false;
    }
    economy.projection_days = static_cast<int>(integer);
    const JsonValue &observed = *member(*value, "observed_season");
    if (!has_exact_keys(observed, {"use_correction", "skips_done", "tab_hours_used"})
        || !get_flag(observed, "use_correction", economy.observed_use_correction)
        || !get_integer(*member(observed, "skips_done"), economy.observed_skips_done)
        || !get_number(*member(observed, "tab_hours_used"), economy.observed_tab_hours_used)) {
        error = "economy.observed_season has missing, unknown or invalid fields.";
        return false;
    }
    return true;
}

void append_json_string(std::ostringstream &output, const char *value)
{
    output << '"';
    for (const unsigned char character : std::string(value)) {
        switch (character) {
        case '"': output << "\\\""; break;
        case '\\': output << "\\\\"; break;
        case '\b': output << "\\b"; break;
        case '\f': output << "\\f"; break;
        case '\n': output << "\\n"; break;
        case '\r': output << "\\r"; break;
        case '\t': output << "\\t"; break;
        default:
            if (character < 0x20) {
                output << "\\u00" << std::hex << std::setw(2) << std::setfill('0')
                    << static_cast<int>(character) << std::dec << std::setfill(' ');
            } else {
                output << static_cast<char>(character);
            }
            break;
        }
    }
    output << '"';
}

const char *chrono_name(PaceChrono chrono)
{
    switch (chrono) {
    case PACE_CHRONO_NONE: return "none";
    case PACE_CHRONO_PASSIVE: return "passive";
    case PACE_CHRONO_YELLOW: return "yellow";
    case PACE_CHRONO_BLUE: return "blue";
    }
    return "";
}

void append_number(std::ostringstream &output, double value)
{
    output << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
}

void append_utc(std::ostringstream &output, long long seconds)
{
    char text[WAVE_API_TIMESTAMP_BYTES] = {};
    format_iso8601_utc(seconds, text, sizeof(text));
    append_json_string(output, text);
}

void append_wave_api_sections(std::ostringstream &output, const Settings &settings)
{
    const WaveApiSettings &api = settings.api;
    output << "  \"api\": {\n    \"nickname\": ";
    append_json_string(output, api.nickname);
    output << ",\n    \"fetch_on_launch\": " << (api.fetch_on_launch ? "true" : "false")
        << ",\n    \"last_attempt\": ";
    if (api.has_last_attempt) {
        output << "{\"at\": ";
        append_utc(output, api.last_attempt_at);
        output << ", \"status\": ";
        append_json_string(output, wave_api_status_name(api.last_status));
        output << ", \"message\": ";
        append_json_string(output, api.last_message);
        output << '}';
    } else {
        output << "null";
    }
    output << "\n  },\n  \"season_window\": ";
    if (api.has_season_window) {
        output << "{\"start\": ";
        append_utc(output, api.season_start);
        output << ", \"end\": ";
        append_utc(output, api.season_end);
        output << '}';
    } else {
        output << "null";
    }
    output << ",\n  \"wave_samples\": [";
    for (size_t index = 0; index < settings.wave_samples.size(); ++index) {
        const WaveSample &sample = settings.wave_samples[index];
        output << (index == 0 ? "\n" : ",\n") << "    {\"server_time\": ";
        append_utc(output, sample.server_time);
        output << ", \"fetched_at\": ";
        append_utc(output, sample.fetched_at);
        output << ", \"wave\": " << sample.wave << ", \"score\": "
            << (sample.score[0] ? sample.score : "null") << ", \"source\": \"api\"";
        if (sample.anomalous) {
            output << ", \"flag\": \"anomalous\"";
        }
        if (sample.time_flag != WAVE_TIME_FLAG_NONE) {
            output << ", \"time_flag\": ";
            append_json_string(output, wave_time_flag_name(sample.time_flag));
        }
        output << '}';
    }
    if (!settings.wave_samples.empty()) {
        output << "\n  ";
    }
    output << "],\n";
}

void append_economy_section(std::ostringstream &output, const EconomyInputs &economy)
{
    const auto flag = [](int value) { return value ? "true" : "false"; };
    output << "  \"economy\": {\n    \"gold_power\": {\n"
        << "      \"use_calculated_income\": " << flag(economy.gp_use_calculated_income)
        << ",\n      \"pace_source\": ";
    append_json_string(output, pace_source_name(economy.gp_pace_source));
    output << ",\n      \"season_income\": " << economy.gp_season_income
        << ",\n      \"include_saved_gold\": " << flag(economy.gp_include_saved_gold)
        << ",\n      \"saved_gold\": " << economy.gp_saved_gold
        << ",\n      \"include_saved_tab_hours\": " << flag(economy.gp_include_saved_tab_hours)
        << ",\n      \"saved_tab_hours\": ";
    append_number(output, economy.gp_saved_tab_hours);
    output << ",\n      \"use_manual_desired_gold\": " << flag(economy.gp_use_manual_desired_gold)
        << ",\n      \"manual_desired_gold\": " << economy.gp_manual_desired_gold
        << "\n    },\n    \"investment\": {\"pace_source\": ";
    append_json_string(output, pace_source_name(economy.investment_pace_source));
    output << ", \"projection_days\": " << economy.projection_days
        << "},\n    \"observed_season\": {\"use_correction\": " << flag(economy.observed_use_correction)
        << ", \"skips_done\": " << economy.observed_skips_done << ", \"tab_hours_used\": ";
    append_number(output, economy.observed_tab_hours_used);
    output << "}\n  },\n";
}

std::string serialize_settings(const Settings &settings)
{
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << "{\n  \"schema_version\": " << kSchemaVersion << ",\n  \"custom_heroes\": [";
    for (size_t index = 0; index < settings.custom_heroes.size(); ++index) {
        const CustomHero &hero = settings.custom_heroes[index];
        output << (index == 0 ? "\n" : ",\n") << "    {\"name\": ";
        append_json_string(output, hero.name);
        output << ", \"target_ratio\": ";
        append_number(output, hero.target_ratio);
        output << ", \"level\": " << hero.level << '}';
    }
    if (!settings.custom_heroes.empty()) {
        output << '\n' << "  ";
    }
    output << "],\n  \"pace\": {\n"
        << "    \"dh_level\": " << settings.pace.dhLevel << ",\n"
        << "    \"golden_horn\": " << (settings.pace.goldenHorn ? "true" : "false") << ",\n"
        << "    \"horn\": " << (settings.pace.horn ? "true" : "false") << ",\n"
        << "    \"game_speed\": ";
    append_number(output, settings.pace.gameSpeed);
    output << ",\n    \"chrono\": ";
    append_json_string(output, chrono_name(settings.pace.chrono));
    output << ",\n    \"ob\": " << (settings.pace.ob ? "true" : "false")
        << ",\n    \"mbf\": " << (settings.pace.mbf ? "true" : "false") << "\n  },\n"
        << "  \"season\": {\n";
    const SeasonInputs &season = settings.season;
    output << "    \"closed_hours\": "; append_number(output, season.closed_hours);
    output << ",\n    \"dragon_hm_hours\": "; append_number(output, season.dragon_hm_hours);
    output << ",\n    \"tab_hours\": "; append_number(output, season.tab_hours);
    output << ",\n    \"skips\": " << season.skips;
    output << ",\n    \"kill_seconds\": "; append_number(output, season.kill_seconds);
    output << ",\n    \"world1_complete\": " << (season.world1_complete ? "true" : "false");
    output << ",\n    \"wheel\": " << (season.wheel ? "true" : "false");
    output << ",\n    \"whip\": " << (season.whip ? "true" : "false");
    output << ",\n    \"fab_hours\": "; append_number(output, season.fab_hours);
    output << ",\n    \"owned_days\": " << season.owned_days;
    output << ",\n    \"custom_golden_tree_hours\": " << season.custom_golden_tree_hours;
    output << ",\n    \"golden_tree_hours\": "; append_number(output, season.golden_tree_hours);
    output << ",\n    \"seasonal_gold_mode\": ";
    append_json_string(output, season.seasonal_gold_mode == SEASONAL_GOLD_AUTO ? "auto" : "manual");
    output << ",\n    \"seasonal_gold_per_tick\": "; append_number(output, season.seasonal_gold_per_tick);
    output << ",\n    \"wave_reference\": ";
    append_json_string(output, season.wave_reference == WAVE_REFERENCE_SHEET ? "sheet" : "precise");
    output << ",\n    \"uc_planner_hours\": "; append_number(output, season.uc_planner_hours);
    output << ",\n    \"uc_to_use\": "; append_number(output, season.uc_to_use);
    output << ",\n    \"ic_period_days\": "; append_number(output, season.ic_period_days);
    output << ",\n    \"unused_uc\": "; append_number(output, season.unused_uc);
    output << "\n  },\n  \"gpw_samples\": [";
    for (size_t index = 0; index < settings.gpw_samples.size(); ++index) {
        const GpwSample &sample = settings.gpw_samples[index];
        output << (index == 0 ? "\n" : ",\n") << "    {\"timestamp\": ";
        append_json_string(output, sample.timestamp);
        output << ", \"wave\": " << sample.wave << ", \"gold\": " << sample.gold << '}';
    }
    if (!settings.gpw_samples.empty()) {
        output << '\n' << "  ";
    }
    output << "],\n";
    append_wave_api_sections(output, settings);
    append_economy_section(output, settings.economy);
    const AppSettings &preferences = settings.preferences;
    const int selected_palette = preferences.palette >= 0
        && preferences.palette < static_cast<int>(ui_palette_count()) ? preferences.palette : 0;
    const char *mode = preferences.theme == 1 ? "light" : "dark";
    const char *text_size = preferences.font_size == 0 ? "small"
        : preferences.font_size == 2 ? "large" : "medium";
    output << "  \"settings\": {\n"
        << "    \"mode\": \"" << mode << "\",\n"
        << "    \"palette_id\": \"" << kUiPaletteDefinitions[selected_palette].id << "\",\n"
        << "    \"text_size\": \"" << text_size << "\",\n"
        << "    \"background_red\": "; append_number(output, preferences.background_red);
    output << ",\n    \"background_green\": "; append_number(output, preferences.background_green);
    output << ",\n    \"background_blue\": "; append_number(output, preferences.background_blue);
    output << ",\n    \"decimal_separator\": " << preferences.decimal_separator
        << ",\n    \"thousands_separator\": " << preferences.thousands_separator
        << ",\n    \"decimal_places\": " << preferences.decimal_places
        << ",\n    \"high_contrast\": " << (preferences.high_contrast ? "true" : "false")
        << ",\n    \"gold_distribution_chart\": \""
        << (preferences.gold_distribution_chart == GOLD_DISTRIBUTION_CHART_HISTOGRAM ? "histogram"
            : preferences.gold_distribution_chart == GOLD_DISTRIBUTION_CHART_PIE ? "pie" : "bars")
        << "\"\n  }\n}\n";
    return output.str();
}

bool equal_settings(const Settings &left, const Settings &right)
{
    const AppSettings &a_preferences = left.preferences;
    const AppSettings &b_preferences = right.preferences;
    if (a_preferences.theme != b_preferences.theme
        || a_preferences.palette != b_preferences.palette
        || a_preferences.background_red != b_preferences.background_red
        || a_preferences.background_green != b_preferences.background_green
        || a_preferences.background_blue != b_preferences.background_blue
        || a_preferences.decimal_separator != b_preferences.decimal_separator
        || a_preferences.thousands_separator != b_preferences.thousands_separator
        || a_preferences.decimal_places != b_preferences.decimal_places
        || a_preferences.font_size != b_preferences.font_size
        || a_preferences.high_contrast != b_preferences.high_contrast
        || a_preferences.appearance_format != b_preferences.appearance_format
        || a_preferences.gold_distribution_chart != b_preferences.gold_distribution_chart) {
        return false;
    }
    if (left.custom_heroes.size() != right.custom_heroes.size()
        || left.gpw_samples.size() != right.gpw_samples.size()) {
        return false;
    }
    for (size_t index = 0; index < left.custom_heroes.size(); ++index) {
        if (std::strcmp(left.custom_heroes[index].name, right.custom_heroes[index].name) != 0
            || left.custom_heroes[index].target_ratio != right.custom_heroes[index].target_ratio
            || left.custom_heroes[index].level != right.custom_heroes[index].level) {
            return false;
        }
    }
    const PaceInputs &a = left.pace;
    const PaceInputs &b = right.pace;
    if (a.dhLevel != b.dhLevel || a.goldenHorn != b.goldenHorn || a.horn != b.horn
        || a.gameSpeed != b.gameSpeed || a.chrono != b.chrono || a.ob != b.ob || a.mbf != b.mbf) {
        return false;
    }
    if (!season_inputs_equal(&left.season, &right.season)
        || !economy_inputs_equal(&left.economy, &right.economy)) {
        return false;
    }
    for (size_t index = 0; index < left.gpw_samples.size(); ++index) {
        const GpwSample &first = left.gpw_samples[index];
        const GpwSample &second = right.gpw_samples[index];
        if (std::strcmp(first.timestamp, second.timestamp) != 0
            || first.wave != second.wave || first.gold != second.gold) {
            return false;
        }
    }
    const WaveApiSettings &p = left.api;
    const WaveApiSettings &q = right.api;
    if (std::strcmp(p.nickname, q.nickname) != 0 || p.fetch_on_launch != q.fetch_on_launch
        || p.has_last_attempt != q.has_last_attempt
        || (p.has_last_attempt && (p.last_attempt_at != q.last_attempt_at
            || p.last_status != q.last_status || std::strcmp(p.last_message, q.last_message) != 0))
        || p.has_season_window != q.has_season_window
        || (p.has_season_window && (p.season_start != q.season_start || p.season_end != q.season_end))
        || left.wave_samples.size() != right.wave_samples.size()) {
        return false;
    }
    for (size_t index = 0; index < left.wave_samples.size(); ++index) {
        const WaveSample &first = left.wave_samples[index];
        const WaveSample &second = right.wave_samples[index];
        if (first.server_time != second.server_time || first.fetched_at != second.fetched_at
            || first.wave != second.wave || std::strcmp(first.score, second.score) != 0
            || first.anomalous != second.anomalous || first.time_flag != second.time_flag) {
            return false;
        }
    }
    return true;
}

bool read_file(const char *path, std::string &contents, bool &exists, std::string &error)
{
    std::error_code file_error;
    exists = std::filesystem::exists(path, file_error);
    if (file_error) {
        error = std::string("Could not inspect ") + path + ": " + file_error.message();
        return false;
    }
    if (!exists) {
        contents.clear();
        return true;
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = std::string("Could not open ") + path + " for reading.";
        return false;
    }
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    if (size < 0 || static_cast<unsigned long long>(size) > kMaximumSettingsSize) {
        error = std::string(path) + " is too large to read safely.";
        return false;
    }
    contents.resize(static_cast<size_t>(size));
    input.seekg(0, std::ios::beg);
    if (size > 0) {
        input.read(&contents[0], size);
    }
    if (!input && size > 0) {
        error = std::string("Could not read ") + path + ".";
        return false;
    }
    return true;
}

bool flush_file(FILE *file)
{
    if (std::fflush(file) != 0) {
        return false;
    }
#ifdef _WIN32
    return _commit(_fileno(file)) == 0;
#else
    return fsync(fileno(file)) == 0;
#endif
}

bool write_file(const char *path, const std::string &contents, std::string &error)
{
    FILE *file = std::fopen(path, "wb");
    if (!file) {
        error = std::string("Could not open ") + path + " for writing.";
        return false;
    }
    const bool written = contents.empty()
        || std::fwrite(contents.data(), 1, contents.size(), file) == contents.size();
    const bool flushed = written && flush_file(file);
    const bool closed = std::fclose(file) == 0;
    if (!written || !flushed || !closed) {
        error = std::string("Could not fully write ") + path + ".";
        return false;
    }
    return true;
}

bool replace_file(const char *source, const char *destination, std::string &error)
{
#ifdef _WIN32
    if (!MoveFileExA(source, destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = std::string("Could not atomically replace ") + destination + ".";
        return false;
    }
#else
    if (std::rename(source, destination) != 0) {
        error = std::string("Could not atomically replace ") + destination + ".";
        return false;
    }
#endif
    return true;
}

bool write_backup(const std::string &contents, std::string &error)
{
    const std::string backup_path = data_file(kSettingsBackupFileName);
    const std::string backup_temporary_path = data_file(kSettingsBackupTemporaryFileName);
    if (!write_file(backup_temporary_path.c_str(), contents, error)) {
        std::remove(backup_temporary_path.c_str());
        return false;
    }
    std::string check;
    bool exists = false;
    if (!read_file(backup_temporary_path.c_str(), check, exists, error) || !exists || check != contents) {
        if (error.empty()) {
            error = "The settings backup could not be verified.";
        }
        std::remove(backup_temporary_path.c_str());
        return false;
    }
    if (!replace_file(backup_temporary_path.c_str(), backup_path.c_str(), error)) {
        std::remove(backup_temporary_path.c_str());
        return false;
    }
    return true;
}

bool commit_settings(const Settings &settings, std::string &error)
{
    if (!validate_settings(settings, error)) {
        return false;
    }
    const std::string settings_path = data_file(kSettingsFileName);
    const std::string temporary_path = data_file(kSettingsTemporaryFileName);
    std::error_code directory_error;
    std::filesystem::create_directories(app_data_dir(), directory_error);
    if (directory_error) {
        error = std::string("Could not create the data directory: ") + directory_error.message();
        return false;
    }

    const std::string serialized = serialize_settings(settings);
    if (!write_file(temporary_path.c_str(), serialized, error)) {
        std::remove(temporary_path.c_str());
        return false;
    }
    std::string temporary_contents;
    bool temporary_exists = false;
    Settings validated_temporary;
    if (!read_file(temporary_path.c_str(), temporary_contents, temporary_exists, error)
        || !temporary_exists
        || !parse_settings_json(temporary_contents, validated_temporary, error)
        || !equal_settings(settings, validated_temporary)) {
        if (error.empty()) {
            error = "The temporary settings JSON failed round-trip validation.";
        }
        std::remove(temporary_path.c_str());
        return false;
    }

    std::string previous_contents;
    bool previous_exists = false;
    if (!read_file(settings_path.c_str(), previous_contents, previous_exists, error)) {
        std::remove(temporary_path.c_str());
        return false;
    }
    if (previous_exists && !write_backup(previous_contents, error)) {
        std::remove(temporary_path.c_str());
        return false;
    }
    if (!replace_file(temporary_path.c_str(), settings_path.c_str(), error)) {
        std::remove(temporary_path.c_str());
        return false;
    }
    return true;
}

bool parse_integer(const std::string &text, long long &value)
{
    const std::string normalized = trim(text);
    if (normalized.empty()) {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const long long parsed = std::strtoll(normalized.c_str(), &end, 10);
    if (errno == ERANGE || !end || *end != '\0') {
        return false;
    }
    value = parsed;
    return true;
}

bool parse_decimal(const std::string &text, double &value)
{
    const std::string normalized = trim(text);
    if (normalized.empty()) {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const double parsed = std::strtod(normalized.c_str(), &end);
    if (errno == ERANGE || !end || *end != '\0' || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

std::vector<std::string> split_csv(const std::string &line)
{
    std::vector<std::string> fields;
    size_t start = 0;
    for (;;) {
        const size_t comma = line.find(',', start);
        fields.push_back(line.substr(start, comma == std::string::npos ? comma : comma - start));
        if (comma == std::string::npos) {
            return fields;
        }
        start = comma + 1;
    }
}

bool read_legacy_csv(const char *path, std::vector<std::string> &lines, std::string &error)
{
    std::error_code file_error;
    const bool exists = std::filesystem::exists(path, file_error);
    if (file_error) {
        error = std::string("Could not inspect legacy file ") + path + ": " + file_error.message();
        return false;
    }
    if (!exists) {
        return true;
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = std::string("Could not open legacy file ") + path + ".";
        return false;
    }
    std::string line;
    size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.size() > 4096) {
            error = std::string(path) + " contains an oversized row at line "
                + std::to_string(line_number) + ".";
            return false;
        }
        if (line.find_first_not_of(" \t") != std::string::npos) {
            lines.push_back(line);
        }
    }
    if (input.bad()) {
        error = std::string("Could not read legacy file ") + path + ".";
        return false;
    }
    return true;
}

bool migrate_custom_heroes(Settings &settings, std::string &error)
{
    std::vector<std::string> lines;
    if (!read_legacy_csv(data_file("custom_heroes.csv").c_str(), lines, error)) {
        return false;
    }
    for (size_t index = 0; index < lines.size(); ++index) {
        const std::vector<std::string> fields = split_csv(lines[index]);
        double ratio = 0.0;
        long long level = 0;
        const std::string name = trim(fields.empty() ? "" : fields[0]);
        if (fields.size() != 3 || name.size() >= sizeof(CustomHero::name)
            || !parse_decimal(fields[1], ratio) || ratio <= 0.0 || ratio > 10.0
            || !parse_integer(fields[2], level)) {
            error = "Invalid custom hero CSV row " + std::to_string(index + 1) + ".";
            return false;
        }
        CustomHero hero = {};
        std::memcpy(hero.name, name.c_str(), name.size() + 1);
        hero.target_ratio = static_cast<float>(ratio);
        hero.level = level;
        settings.custom_heroes.push_back(hero);
    }
    return true;
}

bool migrate_pace(Settings &settings, std::string &error)
{
    std::vector<std::string> lines;
    if (!read_legacy_csv(data_file("pace_data.csv").c_str(), lines, error)) {
        return false;
    }
    if (lines.empty()) {
        return true;
    }
    if (lines.size() != 1) {
        error = "pace_data.csv must contain exactly one non-empty row.";
        return false;
    }
    const std::vector<std::string> fields = split_csv(lines[0]);
    long long values[6] = {};
    double game_speed = 0.0;
    if (fields.size() != 7
        || !parse_integer(fields[0], values[0])
        || !parse_integer(fields[1], values[1])
        || !parse_integer(fields[2], values[2])
        || !parse_decimal(fields[3], game_speed)
        || !parse_integer(fields[4], values[3])
        || !parse_integer(fields[5], values[4])
        || !parse_integer(fields[6], values[5])) {
        error = "pace_data.csv contains an invalid row.";
        return false;
    }
    for (long long value : values) {
        if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            error = "pace_data.csv contains an out-of-range value.";
            return false;
        }
    }
    settings.pace.dhLevel = static_cast<int>(values[0]);
    settings.pace.goldenHorn = static_cast<int>(values[1]);
    settings.pace.horn = static_cast<int>(values[2]);
    settings.pace.gameSpeed = game_speed;
    settings.pace.chrono = static_cast<PaceChrono>(values[3]);
    settings.pace.ob = static_cast<int>(values[4]);
    settings.pace.mbf = static_cast<int>(values[5]);
    return true;
}

bool migrate_season(Settings &settings, std::string &error)
{
    std::vector<std::string> lines;
    if (!read_legacy_csv(data_file("season_data.csv").c_str(), lines, error)) {
        return false;
    }
    if (lines.empty()) {
        return true;
    }
    if (lines.size() != 1) {
        error = "season_data.csv must contain exactly one non-empty row.";
        return false;
    }
    const std::vector<std::string> fields = split_csv(lines[0]);
    if (fields.size() != 20) {
        error = "season_data.csv contains an invalid row.";
        return false;
    }
    double decimals[13] = {};
    const int decimal_indices[] = {0, 1, 2, 4, 8, 9, 10, 14, 16, 18, 19};
    for (int index = 0; index < 11; ++index) {
        if (!parse_decimal(fields[decimal_indices[index]], decimals[index])) {
            error = "season_data.csv contains an invalid numeric value.";
            return false;
        }
    }
    long long integers[9] = {};
    const int integer_indices[] = {3, 5, 6, 7, 11, 12, 13, 15, 17};
    for (int index = 0; index < 9; ++index) {
        if (!parse_integer(fields[integer_indices[index]], integers[index])) {
            error = "season_data.csv contains an invalid integer value.";
            return false;
        }
    }
    for (long long value : integers) {
        if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            error = "season_data.csv contains an out-of-range integer value.";
            return false;
        }
    }
    SeasonInputs &season = settings.season;
    season.closed_hours = decimals[0];
    season.dragon_hm_hours = decimals[1];
    season.tab_hours = decimals[2];
    season.skips = integers[0];
    season.kill_seconds = decimals[3];
    season.world1_complete = static_cast<int>(integers[1]);
    season.wheel = static_cast<int>(integers[2]);
    season.whip = static_cast<int>(integers[3]);
    season.fab_hours = decimals[4];
    // the skipped fields belong to a removed feature.
    season.owned_days = static_cast<int>(integers[5]);
    season.custom_golden_tree_hours = static_cast<int>(integers[6]);
    season.golden_tree_hours = decimals[7];
    season.seasonal_gold_mode = static_cast<SeasonalGoldMode>(integers[7]);
    season.seasonal_gold_per_tick = decimals[8];
    season.wave_reference = static_cast<WaveReference>(integers[8]);
    season.uc_planner_hours = decimals[9];
    season.uc_to_use = decimals[10];
    return true;
}

bool migrate_gpw_samples(Settings &settings, std::string &error)
{
    std::vector<std::string> lines;
    if (!read_legacy_csv(data_file("gpw_samples.csv").c_str(), lines, error)) {
        return false;
    }
    if (lines.size() > GPW_MAX_SAVED_SAMPLES) {
        error = "gpw_samples.csv exceeds the supported sample limit.";
        return false;
    }
    for (size_t index = 0; index < lines.size(); ++index) {
        const std::vector<std::string> fields = split_csv(lines[index]);
        long long wave = 0;
        long long gold = 0;
        if (fields.size() != 3 || fields[0].size() >= GPW_TIMESTAMP_LENGTH
            || !parse_integer(fields[1], wave) || !parse_integer(fields[2], gold)) {
            error = "Invalid GPW sample CSV row " + std::to_string(index + 1) + ".";
            return false;
        }
        GpwSample sample = {};
        std::memcpy(sample.timestamp, fields[0].c_str(), fields[0].size() + 1);
        sample.wave = wave;
        sample.gold = gold;
        settings.gpw_samples.push_back(sample);
    }
    return true;
}

bool migrate_legacy_settings(Settings &settings, std::string &error)
{
    initialize_defaults(settings);
    if (!migrate_custom_heroes(settings, error)
        || !migrate_pace(settings, error)
        || !migrate_season(settings, error)
        || !migrate_gpw_samples(settings, error)
        || !validate_settings(settings, error)) {
        return false;
    }
    return commit_settings(settings, error);
}

bool load_settings(Settings &settings, std::string &error)
{
    std::string contents;
    bool exists = false;
    if (!read_file(data_file(kSettingsFileName).c_str(), contents, exists, error)) {
        return false;
    }
    if (exists) {
        return parse_settings_json(contents, settings, error);
    }
    return migrate_legacy_settings(settings, error);
}

void report_error(const std::string &error)
{
    std::fprintf(stderr, "Settings error: %s\n", error.c_str());
}

bool load_for_operation(Settings &settings)
{
    std::string error;
    if (!load_settings(settings, error)) {
        report_error(error);
        return false;
    }
    return true;
}

bool save_for_operation(const Settings &settings)
{
    std::string error;
    if (!commit_settings(settings, error)) {
        report_error(error);
        return false;
    }
    return true;
}

}

extern "C" int initialize_settings_store(char *error_message, size_t error_size)
{
    Settings settings;
    std::string error;
    const bool initialized = load_settings(settings, error);
    if (!initialized) {
        report_error(error);
    }
    if (error_message && error_size > 0) {
        std::snprintf(error_message, error_size, "%s", initialized ? "" : error.c_str());
    }
    return initialized ? 1 : 0;
}

extern "C" void reset_app_settings(AppSettings *settings)
{
    if (!settings) {
        return;
    }
    Settings defaults;
    initialize_defaults(defaults);
    *settings = defaults.preferences;
}

extern "C" int normalize_appearance_settings(AppSettings *settings, int system_mode)
{
    if (!settings || (system_mode != 0 && system_mode != 1)) {
        return -1;
    }

    const AppSettings previous = *settings;
    if (settings->theme == 2) {
        settings->theme = system_mode;
    } else if (settings->theme != 0 && settings->theme != 1) {
        settings->theme = 0;
    }
    const bool light = settings->theme == 1;
    if (settings->palette < 0
        || settings->palette >= static_cast<int>(ui_palette_count())
        || (light && !kUiPaletteDefinitions[settings->palette].light)
        || (!light && !kUiPaletteDefinitions[settings->palette].dark)) {
        settings->palette = kDefaultPaletteIndex;
    }
    if (settings->font_size < 0 || settings->font_size > 2) {
        settings->font_size = 1;
    }
    settings->high_contrast = settings->high_contrast != 0 ? 1 : 0;
    settings->appearance_format = 1;
    return previous.theme != settings->theme
        || previous.palette != settings->palette
        || previous.font_size != settings->font_size
        || previous.high_contrast != settings->high_contrast
        || previous.appearance_format != settings->appearance_format;
}

extern "C" int load_app_settings(AppSettings *settings)
{
    if (!settings) {
        return 0;
    }
    Settings values;
    if (!load_for_operation(values)) {
        reset_app_settings(settings);
        return 0;
    }
    *settings = values.preferences;
    return 1;
}

extern "C" int save_app_settings(const AppSettings *settings)
{
    if (!settings || !valid_app_settings(*settings)) {
        return 0;
    }
    Settings values;
    if (!load_for_operation(values)) {
        return 0;
    }
    values.preferences = *settings;
    return save_for_operation(values) ? 1 : 0;
}

extern "C" int save_custom_hero(const CustomHero *hero)
{
    if (!hero) {
        return 0;
    }
    CustomHero normalized = *hero;
    normalize_hero_name(normalized);
    if (!valid_hero_name(normalized.name) || !std::isfinite(normalized.target_ratio)
        || normalized.target_ratio <= 0.0f || normalized.target_ratio > 10.0f
        || normalized.level < 1) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    for (const CustomHero &existing : settings.custom_heroes) {
        if (same_hero_name(existing.name, normalized.name)) {
            report_error("A custom hero with that name already exists.");
            return 0;
        }
    }
    settings.custom_heroes.push_back(normalized);
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int load_custom_heroes(CustomHero *heroes, int max_heroes)
{
    if (!heroes || max_heroes <= 0) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    const int count = std::min(max_heroes, static_cast<int>(settings.custom_heroes.size()));
    for (int index = 0; index < count; ++index) {
        heroes[index] = settings.custom_heroes[static_cast<size_t>(index)];
    }
    return count;
}

extern "C" int save_custom_heroes(const CustomHero *heroes, int hero_count)
{
    if (hero_count < 0 || hero_count > 32 || (hero_count > 0 && !heroes)) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    settings.custom_heroes.clear();
    for (int index = 0; index < hero_count; ++index) {
        CustomHero normalized = heroes[index];
        normalize_hero_name(normalized);
        settings.custom_heroes.push_back(normalized);
    }
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int delete_custom_hero(int hero_index)
{
    Settings settings;
    if (!load_for_operation(settings) || hero_index < 0
        || static_cast<size_t>(hero_index) >= settings.custom_heroes.size()) {
        return 0;
    }
    settings.custom_heroes.erase(settings.custom_heroes.begin() + hero_index);
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int save_pace_data(const PaceInputs *inputs)
{
    if (!inputs) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    settings.pace = *inputs;
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int load_pace_data(PaceInputs *inputs)
{
    if (!inputs) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    *inputs = settings.pace;
    return 1;
}

extern "C" int save_season_inputs(const SeasonInputs *inputs)
{
    if (!inputs) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    settings.season = *inputs;
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int load_season_inputs(SeasonInputs *inputs)
{
    if (!inputs) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    *inputs = settings.season;
    return 1;
}

extern "C" void reset_economy_inputs(EconomyInputs *inputs)
{
    if (!inputs) {
        return;
    }
    *inputs = {};
    inputs->gp_use_calculated_income = 1;
    inputs->gp_pace_source = ECONOMY_PACE_RESULTS;
    inputs->gp_season_income = kDefaultGoldPowerSeasonIncome;
    inputs->investment_pace_source = ECONOMY_PACE_SEASON_MODEL;
    inputs->projection_days = kDefaultProjectionDays;
}

extern "C" int validate_economy_inputs(const EconomyInputs *inputs)
{
    const auto is_flag = [](int value) { return value == 0 || value == 1; };
    const auto valid_hours = [](double value) { return std::isfinite(value) && value >= 0.0; };
    return inputs
        && is_flag(inputs->gp_use_calculated_income)
        && (inputs->gp_pace_source == ECONOMY_PACE_HISTORICAL
            || inputs->gp_pace_source == ECONOMY_PACE_RESULTS)
        && inputs->gp_season_income >= 0
        && is_flag(inputs->gp_include_saved_gold) && inputs->gp_saved_gold >= 0
        && is_flag(inputs->gp_include_saved_tab_hours) && valid_hours(inputs->gp_saved_tab_hours)
        && is_flag(inputs->gp_use_manual_desired_gold) && inputs->gp_manual_desired_gold >= 0
        && inputs->investment_pace_source >= ECONOMY_PACE_HISTORICAL
        && inputs->investment_pace_source <= ECONOMY_PACE_SEASON_MODEL
        && inputs->projection_days >= 1
        && is_flag(inputs->observed_use_correction) && inputs->observed_skips_done >= 0
        && valid_hours(inputs->observed_tab_hours_used);
}

extern "C" int economy_inputs_equal(const EconomyInputs *left, const EconomyInputs *right)
{
    return left && right
        && left->gp_use_calculated_income == right->gp_use_calculated_income
        && left->gp_pace_source == right->gp_pace_source
        && left->gp_season_income == right->gp_season_income
        && left->gp_include_saved_gold == right->gp_include_saved_gold
        && left->gp_saved_gold == right->gp_saved_gold
        && left->gp_include_saved_tab_hours == right->gp_include_saved_tab_hours
        && left->gp_saved_tab_hours == right->gp_saved_tab_hours
        && left->gp_use_manual_desired_gold == right->gp_use_manual_desired_gold
        && left->gp_manual_desired_gold == right->gp_manual_desired_gold
        && left->investment_pace_source == right->investment_pace_source
        && left->projection_days == right->projection_days
        && left->observed_use_correction == right->observed_use_correction
        && left->observed_skips_done == right->observed_skips_done
        && left->observed_tab_hours_used == right->observed_tab_hours_used;
}

extern "C" int load_economy_inputs(EconomyInputs *inputs)
{
    if (!inputs) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    *inputs = settings.economy;
    return 1;
}

extern "C" int save_economy_inputs(const EconomyInputs *inputs)
{
    if (!validate_economy_inputs(inputs)) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    settings.economy = *inputs;
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int save_gpw_samples(const GpwSample *samples, int sample_count)
{
    if (sample_count < 0 || sample_count > GPW_MAX_SAVED_SAMPLES
        || (sample_count > 0 && !samples)) {
        return 0;
    }
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    if (sample_count == 0) {
        settings.gpw_samples.clear();
    } else {
        settings.gpw_samples.assign(samples, samples + sample_count);
    }
    return save_for_operation(settings) ? 1 : 0;
}

extern "C" int load_gpw_samples(GpwSample **samples_out)
{
    if (!samples_out) {
        return -1;
    }
    *samples_out = nullptr;
    Settings settings;
    if (!load_for_operation(settings)) {
        return -1;
    }
    if (settings.gpw_samples.empty()) {
        return 0;
    }
    GpwSample *samples = static_cast<GpwSample *>(
        std::malloc(settings.gpw_samples.size() * sizeof(GpwSample)));
    if (!samples) {
        report_error("Could not allocate memory to load GPW samples.");
        return -1;
    }
    std::memcpy(samples, settings.gpw_samples.data(), settings.gpw_samples.size() * sizeof(GpwSample));
    *samples_out = samples;
    return static_cast<int>(settings.gpw_samples.size());
}

extern "C" int load_wave_api_settings(WaveApiSettings *settings)
{
    if (!settings) {
        return 0;
    }
    Settings values;
    if (!load_for_operation(values)) {
        reset_wave_api_settings(settings);
        return 0;
    }
    *settings = values.api;
    return 1;
}

extern "C" int save_wave_api_state(const WaveApiSettings *settings, const WaveSample *sample, int *sample_added)
{
    if (sample_added) {
        *sample_added = 0;
    }
    if (!settings) {
        return 0;
    }
    Settings values;
    if (!load_for_operation(values)) {
        return 0;
    }
    values.api = *settings;
    if (sample) {
        const int existing = static_cast<int>(values.wave_samples.size());
        const int capacity = std::min(existing + 1, WAVE_API_MAX_SAMPLES);
        std::vector<WaveSample> merged = values.wave_samples;
        merged.resize(static_cast<size_t>(std::max(existing, capacity)));
        int added = 0;
        const int count = merge_wave_sample(merged.data(), existing, capacity, sample, &added);
        merged.resize(static_cast<size_t>(count));
        values.wave_samples = std::move(merged);
        if (sample_added) {
            *sample_added = added;
        }
    }
    return save_for_operation(values) ? 1 : 0;
}

extern "C" int load_wave_samples(WaveSample **samples_out)
{
    if (!samples_out) {
        return -1;
    }
    *samples_out = nullptr;
    Settings settings;
    if (!load_for_operation(settings)) {
        return -1;
    }
    if (settings.wave_samples.empty()) {
        return 0;
    }
    WaveSample *samples = static_cast<WaveSample *>(
        std::malloc(settings.wave_samples.size() * sizeof(WaveSample)));
    if (!samples) {
        report_error("Could not allocate memory to load wave samples.");
        return -1;
    }
    std::memcpy(samples, settings.wave_samples.data(), settings.wave_samples.size() * sizeof(WaveSample));
    *samples_out = samples;
    return static_cast<int>(settings.wave_samples.size());
}

extern "C" int clear_wave_samples(void)
{
    Settings settings;
    if (!load_for_operation(settings)) {
        return 0;
    }
    settings.wave_samples.clear();
    return save_for_operation(settings) ? 1 : 0;
}
