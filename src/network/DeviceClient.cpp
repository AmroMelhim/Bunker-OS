#include "network/DeviceClient.h"

#include <ArduinoJson.h>

#include "config/AppConfig.h"
#include "network/PlainText.h"
#include "network/Timestamps.h"

namespace {

constexpr size_t kBodySize = 6144;
// The longest allowed lyrics: 400 lines of 200 characters of up to 4 bytes, with room for JSON
constexpr size_t kLyricsBodySize = 350 * 1024;
constexpr size_t kLineSize = 256;  // One line as plain ASCII

// How long the server may stay silent. It waits for Home Assistant, the devices or the lyrics
// service itself, so these are a little longer than its own limits.
constexpr uint32_t kReadTimeoutMs = 8000;
constexpr uint32_t kLyricsTimeoutMs = 28000;
constexpr uint32_t kCommandTimeoutMs = 25000;

// Keeps ArduinoJson out of the internal memory, which Wi-Fi needs.
class BigAllocator : public ArduinoJson::Allocator {
public:
    void* allocate(size_t size) override { return bigmemory::allocate(size); }
    void deallocate(void* memory) override { bigmemory::release(memory); }
    void* reallocate(void* memory, size_t size) override
    {
        return bigmemory::resize(memory, size);
    }
};
BigAllocator bigAllocator;

DeviceError fromReply(int status, const char* code)
{
    if (status == 401) {
        return DeviceError::BadToken;
    }
    if (status == 404) {
        return strcmp(code, "no_song") == 0     ? DeviceError::NoSong
               : strcmp(code, "no_lyrics") == 0 ? DeviceError::NoLyrics
                                                : DeviceError::NotConfigured;
    }
    if (status == 422) {
        return DeviceError::Refused;
    }
    return status == 503 ? DeviceError::Unavailable : DeviceError::Other;
}

void readNames(JsonVariantConst from, NameList& names)
{
    for (JsonVariantConst name : from.as<JsonArrayConst>()) {
        names.add(name | "");
    }
}

float number(JsonVariantConst value) { return value.is<float>() ? value.as<float>() : NAN; }

void readTimer(const char* ends, int64_t serverTime, uint32_t now, SwitchTime& timer)
{
    const int64_t end = parseIsoTime(ends);
    if (end != 0 && serverTime != 0) {
        const int64_t left = end - serverTime;
        // A timer that has just run out is still "running" until Home Assistant has noticed.
        timer.start(now, (left < 1 ? 1 : left) * 1000);
    }
}

}  // namespace

bool DeviceClient::begin()
{
    _body = static_cast<char*>(bigmemory::allocate(kBodySize));
    return _body != nullptr;
}

// Returns None only for status 200.
DeviceError DeviceClient::exchange(const NetworkConfig& server, http::Request& request, char* into,
                                   size_t size, http::Reply& reply, const Stop& stop)
{
    _message[0] = '\0';
    request.host = server.host;
    request.port = server.port;
    request.token = server.token;
    reply.into[0].data = into;
    reply.into[0].size = size - 1;
    switch (http::exchange(request, reply, stop)) {
        case http::Error::None: break;
        case http::Error::Stopped: return DeviceError::Stopped;
        case http::Error::Timeout: return DeviceError::NoAnswer;
        case http::Error::BadReply: return DeviceError::Other;
        default: return DeviceError::NoServer;
    }
    into[reply.length] = '\0';
    if (reply.status == 200) {
        return DeviceError::None;
    }
    JsonDocument json(&bigAllocator);
    if (deserializeJson(json, into)) {
        json.clear();
    }
    toPlainText(json["error"]["message"] | "", _message, sizeof(_message));
    return fromReply(reply.status, json["error"]["code"] | "");
}

DeviceError DeviceClient::readHome(const NetworkConfig& server, HomeState& home, const Stop& stop)
{
    http::Request request;
    request.path = "/api/v1/home";
    request.replyTimeoutMs = kReadTimeoutMs;
    http::Reply reply;
    const DeviceError error = exchange(server, request, _body, kBodySize, reply, stop);
    if (error != DeviceError::None) {
        return error;
    }
    const uint32_t now = http::clockMs();
    JsonDocument json(&bigAllocator);
    if (deserializeJson(json, _body)) {
        return DeviceError::Other;
    }
    HomeState found;
    found.hasLamp = json["lamp"].is<JsonObjectConst>();
    found.lampOn = json["lamp"]["on"] | false;
    found.hasBulb = json["bulb"].is<JsonObjectConst>();
    found.bulbOn = json["bulb"]["on"] | false;
    const JsonObjectConst ac = json["ac"];
    found.hasAc = !ac.isNull();
    if (found.hasAc) {
        snprintf(found.ac.mode, sizeof(found.ac.mode), "%s", ac["mode"] | "");
        snprintf(found.ac.fan, sizeof(found.ac.fan), "%s", ac["fan"] | "");
        readNames(ac["modes"], found.ac.modes);
        readNames(ac["fan_modes"], found.ac.fans);
        found.ac.temperature = number(ac["temperature"]);
        found.ac.room = number(ac["current_temperature"]);
        found.ac.lowest = number(ac["min_temperature"]);
        found.ac.highest = number(ac["max_temperature"]);
        found.ac.step = number(ac["temperature_step"]);
        readTimer(ac["timers"]["on"] | "", reply.date, now, found.ac.onTimer);
        readTimer(ac["timers"]["off"] | "", reply.date, now, found.ac.offTimer);
    }
    home = found;
    return DeviceError::None;
}

DeviceError DeviceClient::readMedia(const NetworkConfig& server, MediaState& media,
                                    const Stop& stop)
{
    http::Request request;
    request.path = "/api/v1/media";
    request.replyTimeoutMs = kReadTimeoutMs;
    http::Reply reply;
    const DeviceError error = exchange(server, request, _body, kBodySize, reply, stop);
    if (error != DeviceError::None) {
        return error;
    }
    MediaState found;
    found.at = http::clockMs();
    JsonDocument json(&bigAllocator);
    if (deserializeJson(json, _body)) {
        return DeviceError::Other;
    }
    const char* title = json["title"] | "";
    const char* artist = json["artist"] | "";
    found.playing = strcmp(json["state"] | "", "playing") == 0;
    found.song = songId(title, artist);
    size_t lost = 0;
    toPlainText(title, found.title, sizeof(found.title), &lost);
    if (lost > strlen(found.title)) {
        snprintf(found.title, sizeof(found.title), "(title not in English letters)");
    }
    toPlainText(artist, found.artist, sizeof(found.artist));
    found.position = number(json["position"]);
    found.duration = number(json["duration"]);
    found.volume = json["volume"] | -1;  // Not in every version of the server
    media = found;
    return DeviceError::None;
}

DeviceError DeviceClient::readLyrics(const NetworkConfig& server, Lyrics& lyrics, const Stop& stop)
{
    struct Buffer {
        char* data = static_cast<char*>(bigmemory::allocate(kLyricsBodySize));
        ~Buffer() { bigmemory::release(data); }
    } buffer;
    if (buffer.data == nullptr) {
        return DeviceError::Other;
    }
    http::Request request;
    request.path = "/api/v1/media/lyrics";
    request.replyTimeoutMs = kLyricsTimeoutMs;
    http::Reply reply;
    const DeviceError error = exchange(server, request, buffer.data, kLyricsBodySize, reply, stop);
    if (error != DeviceError::None) {
        return error;
    }
    JsonDocument json(&bigAllocator);
    if (deserializeJson(json, buffer.data)) {
        return DeviceError::Other;
    }
    const JsonArrayConst lines = json["lines"];
    const int count = lines.size() < Lyrics::kMostLines ? lines.size() : Lyrics::kMostLines;
    // Converted text can be longer than the original, so leave room for it.
    if (count == 0) {
        return DeviceError::NoLyrics;
    }
    if (!lyrics.reserve(count, reply.length * 2 + kLineSize)) {
        return DeviceError::Other;
    }
    lyrics.song = songId(json["title"] | "", json["artist"] | "");
    lyrics.synced = json["synced"] | false;
    size_t kept = 0;
    size_t lost = 0;
    for (JsonVariantConst line : lines) {
        if (lyrics.count() == count) {
            break;
        }
        const size_t room = lyrics.roomSize() < kLineSize ? lyrics.roomSize() : kLineSize;
        size_t lostHere = 0;
        toPlainText(line["text"] | "", lyrics.room(), room, &lostHere);
        size_t length = strlen(lyrics.room());
        if (lostHere > length) {
            snprintf(lyrics.room(), room, "(other letters)");
            length = strlen(lyrics.room());
        } else {
            kept += length;
        }
        lost += lostHere;
        lyrics.add(line["time"] | 0.0f, length);
    }
    lyrics.readable = lost <= kept;
    return DeviceError::None;
}

DeviceError DeviceClient::readWeather(const NetworkConfig& server, Weather& weather,
                                      const Stop& stop)
{
    http::Request request;
    request.path = "/api/v1/weather";
    request.replyTimeoutMs = config::kWeatherReplyMs;
    http::Reply reply;
    const DeviceError error = exchange(server, request, _body, kBodySize, reply, stop);
    if (error != DeviceError::None) {
        return error;
    }
    Weather found;
    found.at = http::clockMs();
    JsonDocument json(&bigAllocator);
    if (deserializeJson(json, _body)) {
        return DeviceError::Other;
    }
    // Nothing is filled in for a value that is missing, so one of them spoils the reply.
    bool complete = true;
    const auto celsius = [&complete](JsonVariantConst value, int& into) {
        complete = complete && value.is<int>() && value.as<int>() > -100 && value.as<int>() < 100;
        into = value.as<int>();
    };
    const auto flag = [&complete](JsonVariantConst value, bool& into) {
        complete = complete && value.is<bool>();
        into = value.as<bool>();
    };
    celsius(json["now"], found.now);
    celsius(json["high"], found.high);
    celsius(json["low"], found.low);
    static const char* const kPartKeys[Weather::kParts] = {"morning", "noon", "evening", "night"};
    for (int i = 0; i < Weather::kParts; ++i) {
        celsius(json["parts"][kPartKeys[i]], found.parts[i]);
    }
    flag(json["clear"], found.clear);
    flag(json["clouds"], found.clouds);
    flag(json["rain"], found.rain);
    flag(json["snow"], found.snow);
    flag(json["wind"], found.wind);
    flag(json["storm"], found.storm);
    flag(json["is_day"], found.isDay);
    found.updated = parseIsoTime(json["updated"] | "");
    found.received = reply.date;
    if (!complete || found.updated == 0 || found.received == 0) {
        return DeviceError::Other;
    }
    weather = found;
    return DeviceError::None;
}

DeviceError DeviceClient::send(const NetworkConfig& server, const DeviceCommand& command,
                               const Stop& stop)
{
    using Kind = DeviceCommand::Kind;
    JsonDocument json(&bigAllocator);
    const char* path = "/api/v1/home/ac";
    switch (command.kind) {
        case Kind::Lamp:
            path = "/api/v1/home/lamp";
            json["on"] = command.on;
            break;
        case Kind::Bulb:
            path = "/api/v1/home/bulb";
            json["on"] = command.on;
            break;
        case Kind::Brightness:
        case Kind::Warmth:
            path = "/api/v1/home/bulb";
            json[command.kind == Kind::Brightness ? "brightness" : "warmth"] =
                levelId(command.level);
            break;
        case Kind::Mode: json["mode"] = command.name; break;
        case Kind::Temperature: json["temperature"] = command.temperature; break;
        case Kind::Fan: json["fan"] = command.name; break;
        case Kind::TimerOn:
        case Kind::TimerOff:
            path = "/api/v1/home/ac/timer";
            json["action"] = command.kind == Kind::TimerOn ? "on" : "off";
            json["minutes"] = command.minutes;
            break;
        case Kind::TimerCancel:
            path = "/api/v1/home/ac/timer";
            json["action"] = "cancel";
            break;
        case Kind::Volume:
            path = "/api/v1/media/control";
            json["volume"] = command.volume;
            break;
        case Kind::Playback:
        case Kind::Next:
        case Kind::Previous:
            path = "/api/v1/media/control";
            json["action"] = command.kind == Kind::Next       ? "next"
                             : command.kind == Kind::Previous ? "previous"
                             : command.on                     ? "resume"
                                                              : "pause";
            break;
    }
    char body[96];
    http::Request request;
    request.method = "POST";
    request.path = path;
    request.contentType = "application/json";
    request.body[0].data = body;
    request.body[0].size = serializeJson(json, body, sizeof(body));
    request.replyTimeoutMs = kCommandTimeoutMs;
    http::Reply reply;
    return exchange(server, request, _body, kBodySize, reply, stop);
}
