#include "network/BackendClient.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/AppConfig.h"
#include "network/PlainText.h"

namespace {

constexpr size_t kBodySize = 6144;
constexpr size_t kWavHeader = 44;
constexpr int kLostPollsAllowed = 3;
constexpr char kRequests[] = "/api/v1/assistant/requests";

void put(uint8_t* out, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) {
        out[i] = static_cast<uint8_t>(value >> (8 * i));
    }
}

uint32_t get(const uint8_t* in, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value |= static_cast<uint32_t>(in[i]) << (8 * i);
    }
    return value;
}

void writeWavHeader(uint8_t (&header)[kWavHeader], uint32_t samples)
{
    const uint32_t bytes = samples * 2;
    memcpy(header, "RIFF", 4);
    put(header + 4, 36 + bytes, 4);
    memcpy(header + 8, "WAVEfmt ", 8);
    put(header + 16, 16, 4);
    put(header + 20, 1, 2);  // PCM
    put(header + 22, 1, 2);  // Mono
    put(header + 24, config::kSampleRate, 4);
    put(header + 28, config::kSampleRate * 2, 4);
    put(header + 32, 2, 2);
    put(header + 34, 16, 2);
    memcpy(header + 36, "data", 4);
    put(header + 40, bytes, 4);
}

bool validWavHeader(const uint8_t (&header)[kWavHeader])
{
    return memcmp(header, "RIFF", 4) == 0 && memcmp(header + 8, "WAVEfmt ", 8) == 0 &&
           get(header + 20, 2) == 1 && get(header + 22, 2) == 1 &&
           get(header + 24, 4) == config::kSampleRate && get(header + 34, 2) == 16 &&
           memcmp(header + 36, "data", 4) == 0;
}

AssistantError fromHttp(http::Error error)
{
    switch (error) {
        case http::Error::None: return AssistantError::None;
        case http::Error::Stopped: return AssistantError::Stopped;
        case http::Error::BadReply: return AssistantError::Other;
        default: return AssistantError::ServerDown;
    }
}

AssistantError fromStatus(int status)
{
    switch (status) {
        case 401: return AssistantError::BadToken;
        case 429: return AssistantError::ServerBusy;
        case 503: return AssistantError::ServerStarting;
        default: return AssistantError::Other;
    }
}

AssistantError fromCode(const char* code)
{
    if (strcmp(code, "no_speech") == 0) {
        return AssistantError::NoSpeech;
    }
    if (strcmp(code, "ai_timeout") == 0 || strcmp(code, "timeout") == 0) {
        return AssistantError::TimedOut;
    }
    if (strncmp(code, "ai_", 3) == 0 || strcmp(code, "model_missing") == 0) {
        return AssistantError::AiDown;
    }
    return AssistantError::Other;
}

}  // namespace

bool BackendClient::begin()
{
    _body = static_cast<char*>(malloc(kBodySize));
    return _body != nullptr;
}

// For requests with a JSON reply, which ends up in _body.
AssistantError BackendClient::exchange(const NetworkConfig& server, http::Request& request,
                                       int& status, const Stop& stop)
{
    request.host = server.host;
    request.port = server.port;
    request.token = server.token;
    http::Reply reply;
    reply.into[0].data = _body;
    reply.into[0].size = kBodySize - 1;
    const AssistantError error = fromHttp(http::exchange(request, reply, stop));
    status = reply.status;
    _body[error == AssistantError::None ? reply.length : 0] = '\0';
    return error;
}

ServerCheck BackendClient::check(const NetworkConfig& server, const Stop& stop)
{
    ServerCheck result;
    int status = 0;
    http::Request request;
    request.path = "/api/v1/health";
    result.error = exchange(server, request, status, stop);
    if (result.error == AssistantError::Stopped || result.error == AssistantError::ServerDown) {
        return result;
    }
    JsonDocument json;
    if (result.error != AssistantError::None || status != 200 || deserializeJson(json, _body) ||
        strcmp(json["status"] | "", "ok") != 0) {
        result.error = AssistantError::ServerDown;  // Something else answers at this address
        return result;
    }
    toPlainText(json["version"] | "", result.version, sizeof(result.version));
    result.modelLoaded = strcmp(json["assistant"] | "", "not_loaded") != 0;

    // Health needs no token, so this is what checks it.
    request = http::Request();
    request.path = "/api/v1/capabilities";
    result.error = exchange(server, request, status, stop);
    if (result.error == AssistantError::None && status != 200) {
        result.error = fromStatus(status);
    }
    if (result.error == AssistantError::Other) {
        result.error = AssistantError::ServerDown;
    }
    if (result.error != AssistantError::None) {
        return result;
    }
    if (deserializeJson(json, _body)) {
        result.error = AssistantError::ServerStarting;
        return result;
    }
    result.features.known = true;
    result.features.controls = json["controls"] | false;
    result.features.media = json["media"] | false;
    result.features.lyrics = json["lyrics"] | false;
    result.features.weather = json["weather"] | false;
    result.features.homeControl = json["home_control"] | false;
    if (!(json["assistant_voice"] | false)) {
        result.error = AssistantError::ServerStarting;
    }
    return result;
}

Answer BackendClient::ask(const NetworkConfig& server, const int16_t* recording, uint32_t samples,
                          int16_t* audio, uint32_t capacity, const Stop& stop, const Heard& heard)
{
    Answer answer;
    uint8_t header[kWavHeader];
    writeWavHeader(header, samples);
    http::Request request;
    request.method = "POST";
    request.path = kRequests;
    request.contentType = "audio/wav";
    request.body[0].data = header;
    request.body[0].size = sizeof(header);
    request.body[1].data = const_cast<int16_t*>(recording);
    request.body[1].size = samples * sizeof(int16_t);
    request.finishOnceSent = true;  // Without the id, a stopped request can't be cancelled

    const uint32_t started = http::clockMs();
    int status = 0;
    answer.error = exchange(server, request, status, stop);
    if (answer.error != AssistantError::None) {
        return answer;
    }
    if (status != 202) {
        answer.error = fromStatus(status);
        return answer;
    }
    char id[40] = "";
    {
        JsonDocument json;
        const bool parsed = !deserializeJson(json, _body);
        snprintf(id, sizeof(id), "%s", parsed ? json["id"] | "" : "");
    }
    const size_t length = strlen(id);
    if (length == 0 || length != strspn(id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                            "0123456789-_")) {
        answer.error = AssistantError::Other;
        return answer;
    }
    const uint32_t accepted = http::clockMs();
    answer.sendMs = accepted - started;

    bool speech = false;
    answer.error = waitForAnswer(server, id, speech, answer, stop, heard);
    const uint32_t answered = http::clockMs();
    answer.workMs = answered - accepted;
    if (answer.error == AssistantError::None && speech) {
        answer.error = fetchAudio(server, id, audio, capacity, answer.samples, stop);
        answer.fetchMs = http::clockMs() - answered;
        if (answer.error != AssistantError::None && answer.error != AssistantError::Stopped) {
            answer.error = AssistantError::None;  // The text is still worth showing
            answer.samples = 0;
        }
    }
    if (answer.error == AssistantError::Stopped) {
        cancel(server, id);
    }
    return answer;
}

AssistantError BackendClient::waitForAnswer(const NetworkConfig& server, const char* id,
                                            bool& speech, Answer& answer, const Stop& stop,
                                            const Heard& heard)
{
    char path[96];
    snprintf(path, sizeof(path), "%s/%s", kRequests, id);
    int lost = 0;
    for (;;) {
        for (uint32_t waited = 0; waited < config::kAnswerPollMs; waited += 50) {
            if (stop()) {
                return AssistantError::Stopped;
            }
            http::sleepMs(50);
        }
        http::Request request;
        request.path = path;
        int status = 0;
        const AssistantError error = exchange(server, request, status, stop);
        if (error == AssistantError::ServerDown && ++lost < kLostPollsAllowed) {
            continue;  // One bad moment on the Wi-Fi must not lose the answer
        }
        if (error != AssistantError::None) {
            return error;
        }
        lost = 0;
        if (status != 200) {
            return fromStatus(status);
        }
        JsonDocument json;
        if (deserializeJson(json, _body)) {
            return AssistantError::Other;
        }
        if (answer.question[0] == '\0') {
            toPlainText(json["question"] | "", answer.question, sizeof(answer.question));
            if (answer.question[0] != '\0') {
                heard(answer.question);
            }
        }
        const char* state = json["status"] | "";
        const bool done = strcmp(state, "done") == 0;
        if (done || strcmp(state, "failed") == 0) {
            toPlainText(json["answer"] | "", answer.text, sizeof(answer.text));
            answer.triedHome = !json["timings"]["home_seconds"].isNull();
            speech = done && (json["audio_seconds"] | 0.0f) > 0.0f;
            if (done) {
                return AssistantError::None;
            }
            const char* code = json["error"]["code"] | "";
            // Only speaking broke, so the answer can still be read.
            return strcmp(code, "speech_failed") == 0 && answer.text[0] != '\0'
                       ? AssistantError::None
                       : fromCode(code);
        }
        if (strcmp(state, "queued") != 0 && strcmp(state, "thinking") != 0) {
            return AssistantError::Other;
        }
    }
}

AssistantError BackendClient::fetchAudio(const NetworkConfig& server, const char* id,
                                         int16_t* audio, uint32_t capacity, uint32_t& samples,
                                         const Stop& stop)
{
    char path[96];
    snprintf(path, sizeof(path), "%s/%s/audio", kRequests, id);
    AssistantError error = AssistantError::Other;
    for (int attempt = 0; attempt < 2; ++attempt) {
        uint8_t header[kWavHeader];
        http::Request request;
        request.host = server.host;
        request.port = server.port;
        request.token = server.token;
        request.path = path;
        http::Reply reply;
        reply.into[0].data = header;
        reply.into[0].size = sizeof(header);
        reply.into[1].data = audio;
        reply.into[1].size = capacity * sizeof(int16_t);
        error = fromHttp(http::exchange(request, reply, stop));
        if (error == AssistantError::ServerDown) {
            continue;
        }
        if (error == AssistantError::None) {
            if (reply.status != 200) {
                return fromStatus(reply.status);
            }
            if (reply.length <= kWavHeader || !validWavHeader(header)) {
                return AssistantError::Other;
            }
            samples = (reply.length - kWavHeader) / sizeof(int16_t);
        }
        return error;
    }
    return error;
}

// Best effort: a request nobody waits for would only keep the server busy.
void BackendClient::cancel(const NetworkConfig& server, const char* id)
{
    char path[96];
    snprintf(path, sizeof(path), "%s/%s/cancel", kRequests, id);
    http::Request request;
    request.method = "POST";
    request.path = path;
    const uint32_t started = http::clockMs();
    int status = 0;
    exchange(server, request, status, [started] { return http::clockMs() - started > 1500; });
}
