// The lights, the AC, the music and the weather on the home server. Its own task does the waiting, so slow
// devices hold up neither the screen nor the assistant. Everything public runs in the UI loop.
//
// A command shows its result at once. If it fails, the old value comes back and takeFailure()
// says why.
#pragma once

#include <Arduino.h>

#include <memory>

#include "network/DeviceClient.h"
#include "network/NetworkManager.h"
#include "services/DeviceState.h"
#include "services/Lyrics.h"

enum class LyricsState : uint8_t { None, Loading, Ready, Missing, Failed };

class DeviceService {
public:
    enum class Watch : uint8_t { Nothing, Home, Media, Weather };

    explicit DeviceService(NetworkManager& network) : _network(network) {}

    bool begin();
    bool update();  // True when something on the screen may have changed

    // What the open screen shows. Nothing else is asked for, except the weather now and then
    void watch(Watch what);
    void refresh();          // Doesn't wait for the next scheduled reading
    void refreshWeather();   // The same for the weather, while there is none
    bool send(DeviceCommand command);  // False while too many commands are waiting

    const HomeState& home() const { return _home; }
    const MediaState& media() const { return _media; }
    // False until the first reading, and again when several in a row have failed
    bool homeKnown() const { return _homeKnown; }
    bool mediaKnown() const { return _mediaKnown; }
    // Why the last reading failed
    DeviceError problem() const { return _problem; }

    // nullptr while there is none that can still be shown
    const Weather* weather() const;
    // Why the last reading of it failed. None before the first one
    DeviceError weatherProblem() const { return _weatherProblem; }

    LyricsState lyricsState() const { return _lyricsState; }
    const std::shared_ptr<const Lyrics>& lyrics() const { return _lyrics; }

    // The error of a failed command, once
    DeviceError takeFailure();

    // The clock of every time in HomeState and MediaState
    static uint32_t clock() { return http::clockMs(); }

private:
    enum class Stage : uint8_t { Empty, Waiting, Running, Done };
    struct Slot {
        DeviceCommand command;
        Stage stage = Stage::Empty;
        DeviceError error = DeviceError::None;
    };
    static constexpr int kSlots = 4;

    static void taskEntry(void* self);
    void run();
    bool runCommand();
    void poll();
    void fetchLyrics();
    void pollWeather();
    bool interrupted(Watch watching) const;
    void publishLyrics(LyricsState state, std::shared_ptr<const Lyrics> lyrics);
    void rebuild();

    NetworkManager& _network;
    DeviceClient _client;
    TaskHandle_t _task = nullptr;

    // UI loop only
    HomeState _home, _confirmedHome;
    MediaState _media, _confirmedMedia;
    bool _homeKnown = false;
    bool _mediaKnown = false;
    uint32_t _homeReadAt = 0;
    uint32_t _mediaReadAt = 0;
    int _failures = 0;
    DeviceError _problem = DeviceError::None;
    DeviceError _failure = DeviceError::None;
    Weather _weather;
    DeviceError _weatherProblem = DeviceError::None;
    LyricsState _lyricsState = LyricsState::None;
    std::shared_ptr<const Lyrics> _lyrics;

    // Shared, guarded by _lock. Commands are in the order they were given.
    SemaphoreHandle_t _lock = nullptr;
    Slot _slots[kSlots];
    uint32_t _submitted = 0;  // Counts commands. A reading from before the last one is outdated
    bool _readingNew = false;
    Watch _readingOf = Watch::Nothing;
    uint32_t _readingSeen = 0;  // _submitted when the reading began
    DeviceError _readingError = DeviceError::None;
    HomeState _readHome;
    MediaState _readMedia;
    bool _weatherNew = false;
    DeviceError _weatherError = DeviceError::None;
    Weather _readWeather;
    bool _lyricsNew = false;
    LyricsState _incomingState = LyricsState::None;
    std::shared_ptr<const Lyrics> _incomingLyrics;

    volatile Watch _watch = Watch::Nothing;
    volatile bool _refresh = false;
    volatile bool _weatherAsked = false;
    volatile bool _commandWaiting = false;

    // Device task only
    NetworkConfig _server;
    Watch _polled = Watch::Nothing;
    uint32_t _polledAt = 0;
    uint32_t _pollEvery = 0;
    DeviceError _lastError = DeviceError::None;
    uint64_t _song = 0;           // Playing now
    uint64_t _lyricsFor = 0;      // The song whose lyrics are settled: shown, or known missing
    uint32_t _lyricsTriedAt = 0;
    bool _lyricsRetry = false;
    Weather _lastWeather;
    DeviceError _lastWeatherError = DeviceError::None;
    bool _weatherTried = false;
    uint32_t _weatherTriedAt = 0;
};

const char* deviceErrorText(DeviceError error);  // For a failed command. Fits a toast
