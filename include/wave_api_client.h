#ifndef WAVE_API_CLIENT_H
#define WAVE_API_CLIENT_H

// one background request, with a single retry on network errors.

#include "wave_api.h"

#include <memory>
#include <string>

void wave_api_http_get(const std::string &path, int timeout_ms, int *http_status, std::string *body);
int wave_api_http_available();

class WaveApiClient {
public:
    bool start(const char *nickname, long long now_utc);
    // true once, when a started request has finished.
    bool poll(WaveApiFetch *result);
    bool busy() const;

private:
    struct State;
    std::shared_ptr<State> state_;
};

#endif
