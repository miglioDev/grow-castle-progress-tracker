#include "wave_api.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

static const char *kExampleResponse =
    "{\n"
    "  \"code\": 200,\n"
    "  \"message\": \"ok\",\n"
    "  \"result\": {\n"
    "    \"date\": { \"start\": \"2026-12-06T15:00:00\", \"end\": \"2026-12-11T14:59:59\" },\n"
    "    \"list\": [\n"
    "      { \"nick\": \"<nickname>\", \"wave\": 3075000, \"score\": 12345, \"date\": \"2026-12-09T22:30:56.000Z\" }\n"
    "    ]\n"
    "  }\n"
    "}\n";

static long long utc(const char *text)
{
    long long seconds = 0;
    assert(parse_iso8601_utc(text, &seconds));
    return seconds;
}

static const long long kRequestTime = 1796900640;

static WaveApiStatus parseBody(const std::string &body, const char *nick, WaveApiFetch *fetch)
{
    return parse_player_response(200, body.c_str(), body.size(), nick, kRequestTime, fetch);
}

static std::string withPlayer(const std::string &player)
{
    return "{\"code\":200,\"message\":\"ok\",\"result\":{\"date\":{\"start\":\"2026-12-06T15:00:00\","
        "\"end\":\"2026-12-11T14:59:59\"},\"list\":[" + player + "]}}";
}

static void testRequestTimeConstant()
{
    assert(utc("2026-12-10T11:04:00Z") == kRequestTime);
    char text[WAVE_API_TIMESTAMP_BYTES];
    assert(format_iso8601_utc(kRequestTime, text, sizeof(text)));
    assert(std::strcmp(text, "2026-12-10T11:04:00Z") == 0);
}

static void testExampleResponse()
{
    WaveApiFetch fetch = {};
    assert(parseBody(kExampleResponse, "<nickname>", &fetch) == WAVE_API_STATUS_OK);
    assert(fetch.sample.wave == 3075000);
    assert(fetch.sample.server_time == utc("2026-12-09T22:30:56Z"));
    assert(fetch.sample.fetched_at == kRequestTime);
    assert(fetch.sample.time_flag == WAVE_TIME_FLAG_NONE);
    assert(std::strcmp(fetch.sample.score, "12345") == 0);
    assert(fetch.has_season_window);
    assert(fetch.season_start == utc("2026-12-06T15:00:00Z"));
    assert(fetch.season_end == utc("2026-12-11T14:59:59Z"));
    assert(fetch.season_end + 1 - fetch.season_start == 120LL * 3600LL);
}

static void testCaseInsensitiveMatch()
{
    WaveApiFetch fetch = {};
    assert(parseBody(kExampleResponse, "<NickName>", &fetch) == WAVE_API_STATUS_OK);
    assert(fetch.sample.wave == 3075000);
}

static void testOtherNickOnlyIsNotFound()
{
    WaveApiFetch fetch = {};
    assert(parseBody(kExampleResponse, "someone_else", &fetch) == WAVE_API_STATUS_NOT_FOUND);
    assert(fetch.sample.wave == 0);
}

static void testEmptyListIsNotFound()
{
    WaveApiFetch fetch = {};
    assert(parseBody("{\"code\":200,\"message\":\"ok\",\"result\":{\"list\":[]}}", "abc", &fetch)
        == WAVE_API_STATUS_NOT_FOUND);
    assert(parseBody("{\"code\":200,\"message\":\"ok\",\"result\":{}}", "abc", &fetch)
        == WAVE_API_STATUS_NOT_FOUND);
}

static void testApiErrorCode()
{
    WaveApiFetch fetch = {};
    assert(parseBody("{\"code\":404,\"message\":\"not here\"}", "abc", &fetch) == WAVE_API_STATUS_API_ERROR);
    assert(std::strcmp(fetch.message, "not here") == 0);
}

static void testHtmlBodyIsUnavailable()
{
    WaveApiFetch fetch = {};
    assert(parseBody("<html><body>Maintenance</body></html>", "abc", &fetch) == WAVE_API_STATUS_UNAVAILABLE);
    assert(parse_player_response(503, "{}", 2, "abc", kRequestTime, &fetch) == WAVE_API_STATUS_UNAVAILABLE);
}

static void testInvalidWave()
{
    WaveApiFetch fetch = {};
    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":null,\"date\":\"2026-12-09T22:30:56.000Z\"}"),
        "abc", &fetch) == WAVE_API_STATUS_INVALID_DATA);
    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":\"abc\",\"date\":\"2026-12-09T22:30:56.000Z\"}"),
        "abc", &fetch) == WAVE_API_STATUS_INVALID_DATA);
    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":0}"), "abc", &fetch) == WAVE_API_STATUS_INVALID_DATA);
    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":12.5}"), "abc", &fetch) == WAVE_API_STATUS_INVALID_DATA);
}

static void testTimeoutIsUnavailable()
{
    WaveApiFetch fetch = {};
    assert(parse_player_response(0, nullptr, 0, "abc", kRequestTime, &fetch) == WAVE_API_STATUS_UNAVAILABLE);
    assert(fetch.sample.wave == 0);
}

static void testMissingAndFutureServerTime()
{
    WaveApiFetch fetch = {};
    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":100,\"date\":\"yesterday\"}"), "abc", &fetch)
        == WAVE_API_STATUS_OK);
    assert(fetch.sample.server_time == kRequestTime);
    assert(fetch.sample.time_flag == WAVE_TIME_FLAG_SERVER_TIME_MISSING);

    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":100,\"date\":\"2026-12-10T11:09:01Z\"}"), "abc", &fetch)
        == WAVE_API_STATUS_OK);
    assert(fetch.sample.server_time == kRequestTime);
    assert(fetch.sample.time_flag == WAVE_TIME_FLAG_SERVER_TIME_SUSPECT);

    assert(parseBody(withPlayer("{\"nick\":\"abc\",\"wave\":100,\"date\":\"2026-12-10T11:08:59Z\"}"), "abc", &fetch)
        == WAVE_API_STATUS_OK);
    assert(fetch.sample.server_time == utc("2026-12-10T11:08:59Z"));
    assert(fetch.sample.time_flag == WAVE_TIME_FLAG_NONE);
}

static WaveSample makeSample(long long server_time, long long wave)
{
    WaveSample sample = {};
    sample.server_time = server_time;
    sample.fetched_at = server_time + 60;
    sample.wave = wave;
    return sample;
}

static void testSecondLaunchWithSameServerTimeAddsNothing()
{
    WaveSample samples[4] = {};
    int added = 0;
    const WaveSample first = makeSample(utc("2026-12-09T22:30:56Z"), 3075000);
    int count = merge_wave_sample(samples, 0, 4, &first, &added);
    assert(count == 1 && added == 1);
    WaveSample again = first;
    again.fetched_at += 3600;
    count = merge_wave_sample(samples, count, 4, &again, &added);
    assert(count == 1 && added == 0);
}

static void testSamplesStaySortedAndCapped()
{
    WaveSample samples[3] = {};
    int added = 0;
    int count = 0;
    const long long times[] = {300, 100, 200, 400};
    for (long long time : times) {
        const WaveSample sample = makeSample(time, time);
        count = merge_wave_sample(samples, count, 3, &sample, &added);
    }
    assert(count == 3);
    assert(samples[0].server_time == 200 && samples[1].server_time == 300 && samples[2].server_time == 400);
}

static void testLowerApiWaveIsRejected()
{
    assert(check_wave_not_decreasing(2900000, 3000000) == WAVE_API_STATUS_REJECTED);
    assert(check_wave_not_decreasing(3000000, 3000000) == WAVE_API_STATUS_OK);

    CurrentWave current = {};
    resolve_current_wave(1, 3000000, utc("2026-12-09T10:00:00Z"), nullptr, 0, &current);
    assert(current.wave == 3000000 && current.source == CURRENT_WAVE_SOURCE_MANUAL);
}

static void testNewerHigherApiWins()
{
    const WaveSample sample = makeSample(utc("2026-12-09T22:30:56Z"), 3075000);
    CurrentWave current = {};
    resolve_current_wave(1, 3000000, utc("2026-12-09T10:00:00Z"), &sample, 1, &current);
    assert(current.source == CURRENT_WAVE_SOURCE_API);
    assert(current.wave == 3075000);
    assert(current.time == sample.server_time);
    assert(current.levels_older_than_wave);

    const double ratio_before = 360000.0 / 3000000.0;
    const double ratio_after = 360000.0 / (double)current.wave;
    assert(std::fabs(ratio_before - 0.12) < 1e-12);
    assert(std::fabs(ratio_after - 0.11707) < 1e-5);
    assert(std::llround(0.12 * (double)current.wave) == 369000);
}

static void testNewerManualWins()
{
    const WaveSample sample = makeSample(utc("2026-12-09T22:30:56Z"), 3075000);
    CurrentWave current = {};
    resolve_current_wave(1, 3080000, utc("2026-12-10T08:00:00Z"), &sample, 1, &current);
    assert(current.source == CURRENT_WAVE_SOURCE_MANUAL);
    assert(current.wave == 3080000);
    assert(!current.levels_older_than_wave);
}

static void testUrlEncoding()
{
    char url[WAVE_API_URL_BYTES];
    assert(build_wave_api_url("a b_c", url, sizeof(url)));
    assert(std::strcmp(url, "https://raongames.com/growcastle/restapi/season/now/players/a%20b_c") == 0);
    assert(build_wave_api_url("x&y/z", url, sizeof(url)));
    assert(std::strcmp(url, "https://raongames.com/growcastle/restapi/season/now/players/x%26y%2Fz") == 0);
}

static void testNicknameValidation()
{
    assert(validate_wave_api_nickname("ab"));
    assert(!validate_wave_api_nickname("a"));
    assert(!validate_wave_api_nickname(""));
    assert(!validate_wave_api_nickname("tab\there"));
    assert(validate_wave_api_nickname("\xEC\x84\xB1\xEC\xA3\xBC")); // two korean characters
    assert(validate_wave_api_nickname(std::string(40, 'x').c_str()));
    assert(!validate_wave_api_nickname(std::string(41, 'x').c_str()));
    assert(!validate_wave_api_nickname("\xC3"));
}

static void testObservedSeasonPace()
{
    const long long start = utc("2026-12-06T15:00:00Z");
    const WavePoint points[] = {
        {utc("2026-12-09T22:30:00Z"), 3075000},
        {start, 2980000},
    };
    ObservedSeasonPace pace = {};
    calculate_observed_season_pace(points, 2, start, &pace);
    assert(pace.is_valid && !pace.is_partial);
    assert(std::fabs((double)pace.elapsed_hours - 79.5) < 1e-9);
    assert(std::fabs((double)pace.waves - 95000.0) < 1e-9);
    assert(std::llround((double)pace.waves_per_hour) == 1195);
}

static void testObservedSeasonPaceInterpolatesAndFlagsPartial()
{
    const long long start = 1000000;
    const WavePoint around[] = {
        {start - 3600, 1000},
        {start + 3600, 3000},
        {start + 7200, 5000},
    };
    ObservedSeasonPace pace = {};
    calculate_observed_season_pace(around, 3, start, &pace);
    assert(pace.is_valid && !pace.is_partial);
    assert(std::fabs((double)pace.start_wave - 2000.0) < 1e-9);
    assert(std::fabs((double)pace.waves_per_hour - 1500.0) < 1e-9);

    const WavePoint inside[] = {
        {start + 3600, 3000},
        {start + 7200, 5000},
    };
    calculate_observed_season_pace(inside, 2, start, &pace);
    assert(pace.is_valid && pace.is_partial);
    assert(std::fabs((double)pace.waves_per_hour - 2000.0) < 1e-9);

    const WavePoint before_only[] = {
        {start - 7200, 1000},
        {start - 3600, 2000},
    };
    calculate_observed_season_pace(before_only, 2, start, &pace);
    assert(!pace.is_valid);
}

static void testSkipCorrection()
{
    SkipCorrectedLostTime result = {};
    calculate_skip_corrected_lost_time(10.0L, 8500.0L, 0, 0.0L, 4, 170.0L, 0.0L, &result);
    assert(result.is_valid);
    assert(std::fabs((double)result.lost_hours) < 1e-12);

    calculate_skip_corrected_lost_time(10.0L, 8500.0L, 170, 0.0L, 4, 170.0L, 0.0L, &result);
    assert(result.is_valid);
    assert(std::fabs((double)result.corrected_waves - 4250.0) < 1e-9);
    assert(std::fabs((double)result.expected_hours - 5.0) < 1e-12);
    assert(std::fabs((double)result.lost_hours - 5.0) < 1e-12);

    calculate_skip_corrected_lost_time(10.0L, 8500.0L, 0, 2.0L, 4, 170.0L, 0.6L, &result);
    assert(std::fabs((double)result.corrected_waves - 8296.0) < 1e-9);
}

static void testStatusNames()
{
    WaveApiStatus status = WAVE_API_STATUS_OK;
    assert(wave_api_status_from_name("not_found", &status) && status == WAVE_API_STATUS_NOT_FOUND);
    assert(std::strcmp(wave_api_status_name(WAVE_API_STATUS_REJECTED), "rejected") == 0);
    assert(!wave_api_status_from_name("bogus", &status));
}

int main()
{
    testRequestTimeConstant();
    testExampleResponse();
    testCaseInsensitiveMatch();
    testOtherNickOnlyIsNotFound();
    testEmptyListIsNotFound();
    testApiErrorCode();
    testHtmlBodyIsUnavailable();
    testInvalidWave();
    testTimeoutIsUnavailable();
    testMissingAndFutureServerTime();
    testSecondLaunchWithSameServerTimeAddsNothing();
    testSamplesStaySortedAndCapped();
    testLowerApiWaveIsRejected();
    testNewerHigherApiWins();
    testNewerManualWins();
    testUrlEncoding();
    testNicknameValidation();
    testObservedSeasonPace();
    testObservedSeasonPaceInterpolatesAndFlagsPartial();
    testSkipCorrection();
    testStatusNames();
    std::printf("wave_api_tests: all checks passed\n");
    return 0;
}
