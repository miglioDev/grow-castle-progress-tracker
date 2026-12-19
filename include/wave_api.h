#ifndef WAVE_API_H
#define WAVE_API_H

// official grow castle season api. pure functions, times are unix seconds in utc.

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WAVE_API_URL_PREFIX "https://raongames.com/growcastle/restapi/season/now/players/"
#define WAVE_API_HOST "raongames.com"
#define WAVE_API_PATH_PREFIX "/growcastle/restapi/season/now/players/"
#define WAVE_API_TIMEOUT_MS 8000
#define WAVE_API_RETRY_DELAY_MS 2000
#define WAVE_API_REFRESH_COOLDOWN_S 10
#define WAVE_API_NICKNAME_MIN_CHARS 2
#define WAVE_API_NICKNAME_MAX_CHARS 40
#define WAVE_API_NICKNAME_BYTES (WAVE_API_NICKNAME_MAX_CHARS * 4 + 1)
#define WAVE_API_MAX_SAMPLES 2000
#define WAVE_API_FUTURE_TOLERANCE_S 300
#define WAVE_API_MESSAGE_BYTES 256
#define WAVE_API_SCORE_BYTES 32
#define WAVE_API_URL_BYTES 1024
#define WAVE_API_TIMESTAMP_BYTES 24

typedef enum {
    WAVE_API_STATUS_OK = 0,
    WAVE_API_STATUS_UNAVAILABLE,
    WAVE_API_STATUS_NOT_FOUND,
    WAVE_API_STATUS_API_ERROR,
    WAVE_API_STATUS_INVALID_DATA,
    WAVE_API_STATUS_REJECTED
} WaveApiStatus;

typedef enum {
    WAVE_TIME_FLAG_NONE = 0,
    WAVE_TIME_FLAG_SERVER_TIME_MISSING,
    WAVE_TIME_FLAG_SERVER_TIME_SUSPECT
} WaveTimeFlag;

typedef struct {
    long long server_time;
    long long fetched_at;
    long long wave;
    char score[WAVE_API_SCORE_BYTES]; // raw json number, stored but never used
    int anomalous;
    WaveTimeFlag time_flag;
} WaveSample;

typedef struct {
    WaveApiStatus status;
    char message[WAVE_API_MESSAGE_BYTES];
    WaveSample sample;
    int has_season_window;
    long long season_start;
    long long season_end;
} WaveApiFetch;

typedef struct {
    char nickname[WAVE_API_NICKNAME_BYTES];
    int fetch_on_launch;
    int has_last_attempt;
    long long last_attempt_at;
    WaveApiStatus last_status;
    char last_message[WAVE_API_MESSAGE_BYTES];
    int has_season_window;
    long long season_start;
    long long season_end;
} WaveApiSettings;

void reset_wave_api_settings(WaveApiSettings *settings);
const char *wave_api_status_name(WaveApiStatus status);
int wave_api_status_from_name(const char *name, WaveApiStatus *status);
const char *wave_time_flag_name(WaveTimeFlag flag);
int wave_time_flag_from_name(const char *name, WaveTimeFlag *flag);

int parse_iso8601_utc(const char *text, long long *seconds);
int format_iso8601_utc(long long seconds, char *out, size_t out_size);

// an empty nickname means the feature is off.
int validate_wave_api_nickname(const char *nickname);
int build_wave_api_path(const char *nickname, char *out, size_t out_size);
int build_wave_api_url(const char *nickname, char *out, size_t out_size);

// http_status <= 0 means a network failure.
WaveApiStatus parse_player_response(int http_status, const char *body, size_t body_length,
    const char *nickname, long long request_time, WaveApiFetch *result);

WaveApiStatus check_wave_not_decreasing(long long api_wave, long long last_known_wave);

// keeps samples sorted, skips duplicates, drops the oldest over capacity.
int merge_wave_sample(WaveSample *samples, int count, int capacity, const WaveSample *sample, int *added);

typedef enum {
    CURRENT_WAVE_SOURCE_NONE = 0,
    CURRENT_WAVE_SOURCE_MANUAL,
    CURRENT_WAVE_SOURCE_API
} CurrentWaveSource;

typedef struct {
    long long wave;
    long long time;
    CurrentWaveSource source;
    int levels_older_than_wave;
} CurrentWave;

void resolve_current_wave(int has_manual, long long manual_wave, long long manual_time,
    const WaveSample *samples, int sample_count, CurrentWave *result);

typedef struct {
    long long time;
    long long wave;
} WavePoint;

typedef struct {
    int is_valid;
    int is_partial;
    long double start_wave;
    long double start_time;
    long double last_wave;
    long double elapsed_hours;
    long double waves;
    long double waves_per_hour;
} ObservedSeasonPace;

// points can be unsorted, anomalous samples must be left out.
void calculate_observed_season_pace(const WavePoint *points, int count, long long season_start,
    ObservedSeasonPace *result);

typedef struct {
    int is_valid;
    long double corrected_waves;
    long double expected_hours;
    long double lost_hours;
} SkipCorrectedLostTime;

void calculate_skip_corrected_lost_time(long double elapsed_hours, long double observed_waves,
    long long skips_done, long double tab_hours_used, int dh_level, long double rwph,
    long double band_skip, SkipCorrectedLostTime *result);

#ifdef __cplusplus
}
#endif

#endif
