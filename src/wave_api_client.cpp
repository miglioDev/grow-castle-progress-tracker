#include "../include/wave_api_client.h"
#include "../include/app_version.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#endif

#ifdef _WIN32
namespace {

std::wstring widen(const std::string &text)
{
    if (text.empty()) {
        return std::wstring();
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &wide[0], length);
    return wide;
}

}

void wave_api_http_get(const std::string &path, int timeout_ms, int *http_status, std::string *body)
{
    *http_status = 0;
    body->clear();
    HINTERNET session = WinHttpOpen(widen(APP_USER_AGENT).c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        return;
    }
    WinHttpSetTimeouts(session, timeout_ms, timeout_ms, timeout_ms, timeout_ms);
    HINTERNET connection = WinHttpConnect(session, widen(WAVE_API_HOST).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET request = connection
        ? WinHttpOpenRequest(connection, L"GET", widen(path).c_str(), nullptr, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
        : nullptr;
    if (request && WinHttpSendRequest(request, L"Accept: application/json\r\n", static_cast<DWORD>(-1L),
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        && WinHttpReceiveResponse(request, nullptr)) {
        DWORD status = 0;
        DWORD size = sizeof(status);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) {
            // responses are small, cap the body.
            const size_t kMaximumBody = 1024 * 1024;
            bool complete = true;
            for (;;) {
                DWORD available = 0;
                if (!WinHttpQueryDataAvailable(request, &available)) {
                    complete = false;
                    break;
                }
                if (available == 0) {
                    break;
                }
                if (body->size() + available > kMaximumBody) {
                    complete = false;
                    break;
                }
                const size_t offset = body->size();
                body->resize(offset + available);
                DWORD read = 0;
                if (!WinHttpReadData(request, &(*body)[offset], available, &read)) {
                    complete = false;
                    break;
                }
                body->resize(offset + read);
            }
            *http_status = complete ? static_cast<int>(status) : 0;
        }
    }
    if (request) {
        WinHttpCloseHandle(request);
    }
    if (connection) {
        WinHttpCloseHandle(connection);
    }
    WinHttpCloseHandle(session);
}

int wave_api_http_available()
{
    return 1;
}
#else
// no http client here: the app keeps working with manual data.
void wave_api_http_get(const std::string &, int, int *http_status, std::string *body)
{
    *http_status = 0;
    body->clear();
}

int wave_api_http_available()
{
    return 0;
}
#endif

struct WaveApiClient::State {
    std::atomic<bool> done{false};
    WaveApiFetch result{};
};

bool WaveApiClient::start(const char *nickname, long long now_utc)
{
    if (busy()) {
        return false;
    }
    char path[WAVE_API_URL_BYTES];
    if (!build_wave_api_path(nickname, path, sizeof(path))) {
        return false;
    }
    auto state = std::make_shared<State>();
    state_ = state;
    const std::string request_path = path;
    const std::string nick = nickname;
    // detached: closing the app never waits on the network.
    std::thread([state, request_path, nick, now_utc]() {
        int http_status = 0;
        std::string body;
        wave_api_http_get(request_path, WAVE_API_TIMEOUT_MS, &http_status, &body);
        if (http_status <= 0 && wave_api_http_available()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(WAVE_API_RETRY_DELAY_MS));
            wave_api_http_get(request_path, WAVE_API_TIMEOUT_MS, &http_status, &body);
        }
        parse_player_response(http_status, body.data(), body.size(), nick.c_str(), now_utc, &state->result);
        if (http_status <= 0 && !wave_api_http_available()) {
            std::snprintf(state->result.message, sizeof(state->result.message), "%s",
                "No HTTP client on this platform.");
        }
        state->done.store(true);
    }).detach();
    return true;
}

bool WaveApiClient::poll(WaveApiFetch *result)
{
    if (!state_ || !state_->done.load()) {
        return false;
    }
    if (result) {
        *result = state_->result;
    }
    state_.reset();
    return true;
}

bool WaveApiClient::busy() const
{
    return state_ && !state_->done.load();
}
