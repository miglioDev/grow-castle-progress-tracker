#include "../include/wave_api.h"
#include "../include/game_constants.h"
#include "../include/json_parser.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using gcpt_json::JsonParser;
using gcpt_json::JsonType;
using gcpt_json::JsonValue;

void set_message(char *out, size_t size, const std::string &text)
{
    if (out && size > 0) {
        std::snprintf(out, size, "%s", text.c_str());
    }
}

const JsonValue *member(const JsonValue &value, const char *key)
{
    if (value.type != JsonType::Object) {
        return nullptr;
    }
    const auto found = value.object.find(key);
    return found == value.object.end() ? nullptr : &found->second;
}

// days since 1970-01-01 (howard hinnant's algorithm).
long long days_from_civil(long long year, unsigned month, unsigned day)
{
    year -= month <= 2 ? 1 : 0;
    const long long era = (year >= 0 ? year : year - 399) / 400;
    const unsigned year_of_era = static_cast<unsigned>(year - era * 400);
    const unsigned day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const unsigned day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + static_cast<long long>(day_of_era) - 719468;
}

void civil_from_days(long long days, long long &year, unsigned &month, unsigned &day)
{
    days += 719468;
    const long long era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned day_of_era = static_cast<unsigned>(days - era * 146097);
    const unsigned year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    const unsigned day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const unsigned month_index = (5 * day_of_year + 2) / 153;
    day = day_of_year - (153 * month_index + 2) / 5 + 1;
    month = month_index < 10 ? month_index + 3 : month_index - 9;
    year = static_cast<long long>(year_of_era) + era * 400 + (month <= 2 ? 1 : 0);
}

bool is_digit(char character)
{
    return character >= '0' && character <= '9';
}

int read_digits(const char *text, int count)
{
    int value = 0;
    for (int index = 0; index < count; ++index) {
        value = value * 10 + (text[index] - '0');
    }
    return value;
}

// ascii only, other bytes must match exactly.
bool same_nickname(const std::string &left, const char *right)
{
    const size_t length = std::strlen(right);
    if (left.size() != length) {
        return false;
    }
    for (size_t index = 0; index < length; ++index) {
        const unsigned char a = static_cast<unsigned char>(left[index]);
        const unsigned char b = static_cast<unsigned char>(right[index]);
        const unsigned char fa = a < 0x80 ? static_cast<unsigned char>(std::tolower(a)) : a;
        const unsigned char fb = b < 0x80 ? static_cast<unsigned char>(std::tolower(b)) : b;
        if (fa != fb) {
            return false;
        }
    }
    return true;
}

bool parse_positive_integer(const JsonValue &value, long long &output)
{
    if (value.type != JsonType::Number || value.text.find_first_of(".eE-") != std::string::npos) {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const long long parsed = std::strtoll(value.text.c_str(), &end, 10);
    if (errno == ERANGE || !end || *end != '\0' || parsed <= 0) {
        return false;
    }
    output = parsed;
    return true;
}

}

extern "C" void reset_wave_api_settings(WaveApiSettings *settings)
{
    if (!settings) {
        return;
    }
    std::memset(settings, 0, sizeof(*settings));
    settings->fetch_on_launch = 1;
    settings->last_status = WAVE_API_STATUS_OK;
}

extern "C" const char *wave_api_status_name(WaveApiStatus status)
{
    switch (status) {
    case WAVE_API_STATUS_OK: return "ok";
    case WAVE_API_STATUS_UNAVAILABLE: return "unavailable";
    case WAVE_API_STATUS_NOT_FOUND: return "not_found";
    case WAVE_API_STATUS_API_ERROR: return "api_error";
    case WAVE_API_STATUS_INVALID_DATA: return "invalid_data";
    case WAVE_API_STATUS_REJECTED: return "rejected";
    }
    return "";
}

extern "C" int wave_api_status_from_name(const char *name, WaveApiStatus *status)
{
    const WaveApiStatus all[] = {
        WAVE_API_STATUS_OK, WAVE_API_STATUS_UNAVAILABLE, WAVE_API_STATUS_NOT_FOUND,
        WAVE_API_STATUS_API_ERROR, WAVE_API_STATUS_INVALID_DATA, WAVE_API_STATUS_REJECTED
    };
    if (!name || !status) {
        return 0;
    }
    for (WaveApiStatus candidate : all) {
        if (std::strcmp(name, wave_api_status_name(candidate)) == 0) {
            *status = candidate;
            return 1;
        }
    }
    return 0;
}

extern "C" const char *wave_time_flag_name(WaveTimeFlag flag)
{
    switch (flag) {
    case WAVE_TIME_FLAG_NONE: return "";
    case WAVE_TIME_FLAG_SERVER_TIME_MISSING: return "server_time_missing";
    case WAVE_TIME_FLAG_SERVER_TIME_SUSPECT: return "server_time_suspect";
    }
    return "";
}

extern "C" int wave_time_flag_from_name(const char *name, WaveTimeFlag *flag)
{
    if (!name || !flag) {
        return 0;
    }
    if (std::strcmp(name, "server_time_missing") == 0) {
        *flag = WAVE_TIME_FLAG_SERVER_TIME_MISSING;
        return 1;
    }
    if (std::strcmp(name, "server_time_suspect") == 0) {
        *flag = WAVE_TIME_FLAG_SERVER_TIME_SUSPECT;
        return 1;
    }
    return 0;
}

extern "C" int parse_iso8601_utc(const char *text, long long *seconds)
{
    if (!text || !seconds || std::strlen(text) < 19) {
        return 0;
    }
    const int digit_positions[] = {0, 1, 2, 3, 5, 6, 8, 9, 11, 12, 14, 15, 17, 18};
    for (int position : digit_positions) {
        if (!is_digit(text[position])) {
            return 0;
        }
    }
    if (text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' || text[16] != ':') {
        return 0;
    }
    const int year = read_digits(text, 4);
    const int month = read_digits(text + 5, 2);
    const int day = read_digits(text + 8, 2);
    const int hour = read_digits(text + 11, 2);
    const int minute = read_digits(text + 14, 2);
    const int second = read_digits(text + 17, 2);
    const char *rest = text + 19;
    if (*rest == '.') {
        ++rest;
        if (!is_digit(*rest)) {
            return 0;
        }
        while (is_digit(*rest)) {
            ++rest;
        }
    }
    if (*rest == 'Z') {
        ++rest;
    }
    if (*rest != '\0') {
        return 0;
    }
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    const int days_in_month[] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > days_in_month[month - 1]
        || hour > 23 || minute > 59 || second > 59) {
        return 0;
    }
    *seconds = days_from_civil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) * 86400LL
        + hour * 3600LL + minute * 60LL + second;
    return 1;
}

extern "C" int format_iso8601_utc(long long seconds, char *out, size_t out_size)
{
    if (!out || out_size < WAVE_API_TIMESTAMP_BYTES || seconds < 0) {
        return 0;
    }
    const long long days = seconds / 86400;
    const long long remainder = seconds % 86400;
    long long year = 0;
    unsigned month = 0;
    unsigned day = 0;
    civil_from_days(days, year, month, day);
    std::snprintf(out, out_size, "%04lld-%02u-%02uT%02lld:%02lld:%02lldZ", year, month, day,
        remainder / 3600, (remainder % 3600) / 60, remainder % 60);
    return 1;
}

extern "C" int validate_wave_api_nickname(const char *nickname)
{
    if (!nickname) {
        return 0;
    }
    int characters = 0;
    const unsigned char *cursor = reinterpret_cast<const unsigned char *>(nickname);
    while (*cursor) {
        unsigned int codepoint = 0;
        int continuation = 0;
        if (*cursor < 0x80) {
            codepoint = *cursor;
        } else if ((*cursor & 0xe0) == 0xc0) {
            codepoint = *cursor & 0x1f;
            continuation = 1;
        } else if ((*cursor & 0xf0) == 0xe0) {
            codepoint = *cursor & 0x0f;
            continuation = 2;
        } else if ((*cursor & 0xf8) == 0xf0) {
            codepoint = *cursor & 0x07;
            continuation = 3;
        } else {
            return 0;
        }
        ++cursor;
        for (int index = 0; index < continuation; ++index, ++cursor) {
            if ((*cursor & 0xc0) != 0x80) {
                return 0;
            }
            codepoint = (codepoint << 6) | (*cursor & 0x3f);
        }
        if (codepoint < 0x20 || (codepoint >= 0x7f && codepoint <= 0x9f)) {
            return 0;
        }
        if (++characters > WAVE_API_NICKNAME_MAX_CHARS) {
            return 0;
        }
    }
    return characters >= WAVE_API_NICKNAME_MIN_CHARS;
}

extern "C" int build_wave_api_path(const char *nickname, char *out, size_t out_size)
{
    if (!out || out_size == 0 || !validate_wave_api_nickname(nickname)) {
        return 0;
    }
    static const char hex[] = "0123456789ABCDEF";
    std::string path = WAVE_API_PATH_PREFIX;
    for (const unsigned char *cursor = reinterpret_cast<const unsigned char *>(nickname); *cursor; ++cursor) {
        const unsigned char character = *cursor;
        if ((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')
            || is_digit(static_cast<char>(character)) || character == '-' || character == '_'
            || character == '.' || character == '~') {
            path.push_back(static_cast<char>(character));
        } else {
            path.push_back('%');
            path.push_back(hex[character >> 4]);
            path.push_back(hex[character & 0x0f]);
        }
    }
    if (path.size() + 1 > out_size) {
        return 0;
    }
    std::memcpy(out, path.c_str(), path.size() + 1);
    return 1;
}

extern "C" int build_wave_api_url(const char *nickname, char *out, size_t out_size)
{
    char path[WAVE_API_URL_BYTES];
    if (!build_wave_api_path(nickname, path, sizeof(path))) {
        return 0;
    }
    const int written = std::snprintf(out, out_size, "https://%s%s", WAVE_API_HOST, path);
    return written > 0 && static_cast<size_t>(written) < out_size;
}

extern "C" WaveApiStatus parse_player_response(int http_status, const char *body, size_t body_length,
    const char *nickname, long long request_time, WaveApiFetch *result)
{
    if (!result) {
        return WAVE_API_STATUS_INVALID_DATA;
    }
    std::memset(result, 0, sizeof(*result));
    auto fail = [result](WaveApiStatus status, const std::string &message) {
        result->status = status;
        set_message(result->message, sizeof(result->message), message);
        return status;
    };

    if (http_status <= 0) {
        return fail(WAVE_API_STATUS_UNAVAILABLE, "Network error or timeout.");
    }
    if (http_status != 200) {
        return fail(WAVE_API_STATUS_UNAVAILABLE, "HTTP status " + std::to_string(http_status) + ".");
    }
    if (!body) {
        return fail(WAVE_API_STATUS_UNAVAILABLE, "Empty response.");
    }
    const std::string text(body, body_length);
    JsonValue root;
    std::string error;
    JsonParser parser(text);
    if (!parser.parse(root, error) || root.type != JsonType::Object) {
        return fail(WAVE_API_STATUS_UNAVAILABLE, "The response is not JSON (maintenance or proxy page).");
    }

    const JsonValue *code = member(root, "code");
    long long code_value = 0;
    if (!code || !parse_positive_integer(*code, code_value) || code_value != 200) {
        const JsonValue *message = member(root, "message");
        return fail(WAVE_API_STATUS_API_ERROR,
            message && message->type == JsonType::String ? message->text : "API error code.");
    }

    const JsonValue *payload = member(root, "result");
    const JsonValue *list = payload ? member(*payload, "list") : nullptr;
    if (!list || list->type != JsonType::Array || list->array.empty()) {
        return fail(WAVE_API_STATUS_NOT_FOUND, "Nickname not found in the current season.");
    }
    // exact match only, never fall back to the first result.
    const JsonValue *player = nullptr;
    for (const JsonValue &entry : list->array) {
        const JsonValue *nick = member(entry, "nick");
        if (nick && nick->type == JsonType::String && nickname && same_nickname(nick->text, nickname)) {
            player = &entry;
            break;
        }
    }
    if (!player) {
        return fail(WAVE_API_STATUS_NOT_FOUND, "Nickname not found in the current season.");
    }

    WaveSample &sample = result->sample;
    const JsonValue *wave = member(*player, "wave");
    if (!wave || !parse_positive_integer(*wave, sample.wave)) {
        return fail(WAVE_API_STATUS_INVALID_DATA, "The API wave is not a positive integer.");
    }
    const JsonValue *score = member(*player, "score");
    if (score && score->type == JsonType::Number && score->text.size() < sizeof(sample.score)) {
        std::memcpy(sample.score, score->text.c_str(), score->text.size() + 1);
    }
    sample.fetched_at = request_time;
    const JsonValue *date = member(*player, "date");
    if (!date || date->type != JsonType::String || !parse_iso8601_utc(date->text.c_str(), &sample.server_time)) {
        sample.server_time = request_time;
        sample.time_flag = WAVE_TIME_FLAG_SERVER_TIME_MISSING;
    } else if (sample.server_time > request_time + WAVE_API_FUTURE_TOLERANCE_S) {
        sample.server_time = request_time;
        sample.time_flag = WAVE_TIME_FLAG_SERVER_TIME_SUSPECT;
    }

    const JsonValue *window = member(*payload, "date");
    const JsonValue *start = window ? member(*window, "start") : nullptr;
    const JsonValue *end = window ? member(*window, "end") : nullptr;
    if (start && end && start->type == JsonType::String && end->type == JsonType::String
        && parse_iso8601_utc(start->text.c_str(), &result->season_start)
        && parse_iso8601_utc(end->text.c_str(), &result->season_end)
        && result->season_end > result->season_start) {
        result->has_season_window = 1;
    } else {
        result->season_start = 0;
        result->season_end = 0;
    }
    result->status = WAVE_API_STATUS_OK;
    return WAVE_API_STATUS_OK;
}

extern "C" WaveApiStatus check_wave_not_decreasing(long long api_wave, long long last_known_wave)
{
    return api_wave < last_known_wave ? WAVE_API_STATUS_REJECTED : WAVE_API_STATUS_OK;
}

extern "C" int merge_wave_sample(WaveSample *samples, int count, int capacity, const WaveSample *sample, int *added)
{
    if (added) {
        *added = 0;
    }
    if (!samples || !sample || count < 0 || capacity <= 0 || count > capacity) {
        return count < 0 ? 0 : count;
    }
    long long latest = 0;
    bool has_latest = false;
    for (int index = 0; index < count; ++index) {
        if (!has_latest || samples[index].server_time > latest) {
            latest = samples[index].server_time;
            has_latest = true;
        }
    }
    if (has_latest && sample->server_time == latest) {
        return count;
    }
    if (count == capacity) {
        std::memmove(samples, samples + 1, sizeof(WaveSample) * static_cast<size_t>(count - 1));
        --count;
    }
    int position = count;
    while (position > 0 && samples[position - 1].server_time > sample->server_time) {
        samples[position] = samples[position - 1];
        --position;
    }
    samples[position] = *sample;
    if (added) {
        *added = 1;
    }
    return count + 1;
}

extern "C" void resolve_current_wave(int has_manual, long long manual_wave, long long manual_time,
    const WaveSample *samples, int sample_count, CurrentWave *result)
{
    if (!result) {
        return;
    }
    std::memset(result, 0, sizeof(*result));
    const WaveSample *latest = nullptr;
    for (int index = 0; samples && index < sample_count; ++index) {
        if (!latest || samples[index].server_time > latest->server_time) {
            latest = &samples[index];
        }
    }
    if (latest && (!has_manual
        || (latest->server_time > manual_time && latest->wave >= manual_wave))) {
        result->wave = latest->wave;
        result->time = latest->server_time;
        result->source = CURRENT_WAVE_SOURCE_API;
        result->levels_older_than_wave = has_manual ? 1 : 0;
        return;
    }
    if (has_manual) {
        result->wave = manual_wave;
        result->time = manual_time;
        result->source = CURRENT_WAVE_SOURCE_MANUAL;
    }
}

extern "C" void calculate_observed_season_pace(const WavePoint *points, int count, long long season_start,
    ObservedSeasonPace *result)
{
    if (!result) {
        return;
    }
    std::memset(result, 0, sizeof(*result));
    if (!points || count < 2) {
        return;
    }
    std::vector<WavePoint> sorted(points, points + count);
    std::stable_sort(sorted.begin(), sorted.end(),
        [](const WavePoint &left, const WavePoint &right) { return left.time < right.time; });
    const WavePoint *before = nullptr;
    const WavePoint *after = nullptr;
    for (const WavePoint &point : sorted) {
        if (point.time <= season_start) {
            before = &point;
        } else if (!after) {
            after = &point;
        }
    }
    const WavePoint &last = sorted.back();
    if (!after) {
        return;
    }
    if (before) {
        result->start_time = static_cast<long double>(season_start);
        if (before->time == season_start) {
            result->start_wave = static_cast<long double>(before->wave);
        } else {
            const long double fraction = static_cast<long double>(season_start - before->time)
                / static_cast<long double>(after->time - before->time);
            result->start_wave = static_cast<long double>(before->wave)
                + fraction * static_cast<long double>(after->wave - before->wave);
        }
    } else {
        // no point before the start: use the first one of the season.
        result->is_partial = 1;
        result->start_time = static_cast<long double>(after->time);
        result->start_wave = static_cast<long double>(after->wave);
    }
    result->last_wave = static_cast<long double>(last.wave);
    result->elapsed_hours = (static_cast<long double>(last.time) - result->start_time) / GAME_SECONDS_PER_HOUR;
    if (result->elapsed_hours <= 0.0L) {
        return;
    }
    result->waves = result->last_wave - result->start_wave;
    result->waves_per_hour = result->waves / result->elapsed_hours;
    result->is_valid = std::isfinite(result->waves_per_hour) ? 1 : 0;
}

extern "C" void calculate_skip_corrected_lost_time(long double elapsed_hours, long double observed_waves,
    long long skips_done, long double tab_hours_used, int dh_level, long double rwph,
    long double band_skip, SkipCorrectedLostTime *result)
{
    if (!result) {
        return;
    }
    std::memset(result, 0, sizeof(*result));
    if (!std::isfinite(elapsed_hours) || elapsed_hours <= 0.0L || !std::isfinite(observed_waves)
        || skips_done < 0 || !std::isfinite(tab_hours_used) || tab_hours_used < 0.0L
        || dh_level < 0 || dh_level > 5 || !std::isfinite(rwph) || rwph <= 0.0L
        || !std::isfinite(band_skip) || band_skip < 0.0L) {
        return;
    }
    const long double dh_advance = static_cast<long double>(dh_level) + 1.0L;
    const long double wph_no_bands = rwph * dh_advance;
    result->corrected_waves = observed_waves
        - static_cast<long double>(skips_done) * (GAME_SKIP_SIZE - dh_advance)
        - rwph * band_skip * tab_hours_used;
    result->expected_hours = result->corrected_waves / wph_no_bands;
    result->lost_hours = std::max(elapsed_hours - result->expected_hours, 0.0L);
    result->is_valid = 1;
}
