#include "services/DeviceService.h"

#include "config/AppConfig.h"

namespace {

class Lock {
public:
    explicit Lock(SemaphoreHandle_t handle) : _handle(handle)
    {
        xSemaphoreTake(_handle, portMAX_DELAY);
    }
    ~Lock() { xSemaphoreGive(_handle); }

private:
    SemaphoreHandle_t _handle;
};

const char* errorName(DeviceError error)
{
    switch (error) {
        case DeviceError::None: return "OK";
        case DeviceError::NoServer: return "server not reachable";
        case DeviceError::NoAnswer: return "no answer in time";
        case DeviceError::BadToken: return "token refused";
        case DeviceError::NotConfigured: return "not set up on the server";
        case DeviceError::Unavailable: return "devices not available";
        case DeviceError::Refused: return "refused as invalid, a firmware bug";
        default: return "unexpected reply";
    }
}

}  // namespace

const char* deviceErrorText(DeviceError error)
{
    switch (error) {
        case DeviceError::NoServer: return "SERVER NOT REACHABLE";
        case DeviceError::NoAnswer: return "NO ANSWER: CHECK IT";
        case DeviceError::BadToken: return "THE TOKEN IS WRONG";
        case DeviceError::NotConfigured: return "NOT SET UP ON SERVER";
        case DeviceError::Unavailable: return "THE DEVICE DIDN'T CONFIRM";
        case DeviceError::Refused: return "THE SERVER REFUSED THAT";
        case DeviceError::Stopped: return "NO WI-FI CONNECTION";
        default: return "THAT DIDN'T WORK";
    }
}

bool DeviceService::begin()
{
    _lock = xSemaphoreCreateMutex();
    if (_lock == nullptr || !_client.begin()) {
        return false;
    }
    return xTaskCreatePinnedToCore(taskEntry, "devices", 10240, this, 2, &_task, 0) == pdPASS;
}

// ---- UI loop ----

void DeviceService::watch(Watch what)
{
    if (what == _watch) {
        return;
    }
    _watch = what;
    _failures = 0;
    _problem = DeviceError::None;
    if (what == Watch::Home) {
        // Older values could be wrong by now
        _homeKnown = _homeKnown && millis() - _homeReadAt < config::kReadingFreshMs;
    } else if (what == Watch::Media) {
        _mediaKnown = _mediaKnown && millis() - _mediaReadAt < config::kReadingFreshMs;
    }
    refresh();
}

void DeviceService::refresh()
{
    _refresh = true;
    if (_task != nullptr) {
        xTaskNotifyGive(_task);
    }
}

void DeviceService::refreshWeather()
{
    _weatherAsked = true;
    if (_task != nullptr) {
        xTaskNotifyGive(_task);
    }
}

bool DeviceService::send(DeviceCommand command)
{
    if (_task == nullptr) {
        return false;
    }
    command.at = clock();
    {
        Lock lock(_lock);
        int used = 0;
        while (used < kSlots && _slots[used].stage != Stage::Empty) {
            ++used;
        }
        if (used > 0 && _slots[used - 1].stage == Stage::Waiting &&
            command.replaces(_slots[used - 1].command)) {
            --used;
        } else if (used == kSlots) {
            return false;
        }
        _slots[used].command = command;
        _slots[used].error = DeviceError::None;
        _slots[used].stage = Stage::Waiting;
        ++_submitted;
        _commandWaiting = true;
    }
    rebuild();
    xTaskNotifyGive(_task);
    return true;
}

DeviceError DeviceService::takeFailure()
{
    const DeviceError failure = _failure;
    _failure = DeviceError::None;
    return failure;
}

// What is shown: the last reading with every unfinished command on top.
void DeviceService::rebuild()
{
    _home = _confirmedHome;
    _media = _confirmedMedia;
    Lock lock(_lock);
    for (const Slot& slot : _slots) {
        if (slot.stage != Stage::Empty && slot.error == DeviceError::None) {
            slot.command.applyTo(_home);
            slot.command.applyTo(_media);
        }
    }
}

const Weather* DeviceService::weather() const
{
    return _weather.usable(clock()) ? &_weather : nullptr;
}

bool DeviceService::update()
{
    if (_lock == nullptr) {
        return false;
    }
    bool changed = false;
    {
        Lock lock(_lock);
        while (_slots[0].stage == Stage::Done) {
            if (_slots[0].error == DeviceError::None) {
                _slots[0].command.applyTo(_confirmedHome);
                _slots[0].command.applyTo(_confirmedMedia);
            } else {
                _failure = _slots[0].error;
            }
            for (int i = 1; i < kSlots; ++i) {
                _slots[i - 1] = _slots[i];
            }
            _slots[kSlots - 1] = Slot();
            changed = true;
        }
        if (_readingNew) {
            _readingNew = false;
            if (_readingOf == _watch && _readingSeen == _submitted) {
                changed = true;
                bool& known = _watch == Watch::Home ? _homeKnown : _mediaKnown;
                if (_readingError == DeviceError::None) {
                    _failures = 0;
                    _problem = DeviceError::None;
                    known = true;
                    (_watch == Watch::Home ? _homeReadAt : _mediaReadAt) = millis();
                    if (_watch == Watch::Home) {
                        const Level brightness = _confirmedHome.brightness;
                        const Level warmth = _confirmedHome.warmth;
                        _confirmedHome = _readHome;
                        _confirmedHome.brightness = brightness;
                        _confirmedHome.warmth = warmth;
                    } else {
                        const MediaState before = _confirmedMedia;
                        _confirmedMedia = _readMedia;
                        _confirmedMedia.follow(before);
                    }
                } else {
                    _problem = _readingError;
                    // One lost reading isn't worth clearing the screen for
                    if (++_failures >= 2 || _problem == DeviceError::BadToken ||
                        _problem == DeviceError::NotConfigured) {
                        known = false;
                    }
                }
            }
        }
        if (_weatherNew) {
            _weatherNew = false;
            changed = true;
            _weatherProblem = _weatherError;
            if (_weatherError == DeviceError::None) {
                _weather = _readWeather;
            } else if (_weatherError == DeviceError::NotConfigured) {
                _weather = Weather();  // Switched off, so the old values go too
            }
        }
        if (_lyricsNew) {
            changed = true;
            _lyricsNew = false;
            _lyricsState = _incomingState;
            _lyrics = std::move(_incomingLyrics);
            _incomingLyrics.reset();
        }
    }
    if (changed) {
        rebuild();
    }
    return changed;
}

// ---- Device task ----

void DeviceService::taskEntry(void* self) { static_cast<DeviceService*>(self)->run(); }

void DeviceService::run()
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        while (runCommand()) {
        }
        poll();
    }
}

bool DeviceService::runCommand()
{
    DeviceCommand command;
    int index = 0;
    {
        Lock lock(_lock);
        while (index < kSlots && _slots[index].stage != Stage::Waiting) {
            ++index;
        }
        if (index == kSlots) {
            _commandWaiting = false;
            return false;
        }
        _slots[index].stage = Stage::Running;
        command = _slots[index].command;
    }
    _server = _network.config();
    const DeviceError error = _network.online() ? _client.send(_server, command, [this] {
        return !_network.online();
    })
                                                : DeviceError::Stopped;
    if (error != DeviceError::None) {
        Serial.printf("DEVICES: command failed, %s. %s\n", errorName(error),
                      error == DeviceError::Refused ? _client.lastMessage() : "");
    }
    {
        // The UI loop may have removed finished commands before this one, so look again.
        Lock lock(_lock);
        for (Slot& slot : _slots) {
            if (slot.stage == Stage::Running) {
                slot.stage = Stage::Done;
                slot.error = error;
            }
        }
    }
    // The devices need a moment before a reading shows the change.
    _refresh = false;
    _polledAt = millis();
    _pollEvery = config::kReadAfterCommandMs;
    return true;
}

// Something more urgent than a reading has come up.
bool DeviceService::interrupted(Watch watching) const
{
    return _commandWaiting || _watch != watching || !_network.online();
}

void DeviceService::poll()
{
    const Watch watching = _watch;
    if (watching == Watch::Nothing || watching == Watch::Weather) {
        _polled = watching;
        pollWeather();
        return;
    }
    if (!_network.online()) {
        return;  // The screens show the Wi-Fi's own state
    }
    if (watching != _polled) {
        _polled = watching;
        // A command that has just been sent still gets its time, also after a change of screen.
        if (_pollEvery != config::kReadAfterCommandMs) {
            _pollEvery = 0;
        }
    } else if (_refresh) {
        _pollEvery = 0;
    }
    if (millis() - _polledAt < _pollEvery) {
        if (watching == Watch::Media) {
            fetchLyrics();
        }
        return;
    }
    _refresh = false;

    uint32_t seen;
    {
        Lock lock(_lock);
        seen = _submitted;
        if (_commandWaiting) {
            return;
        }
    }
    _server = _network.config();
    const auto stop = [this, watching] { return interrupted(watching); };
    HomeState home;
    MediaState media;
    const DeviceError error = watching == Watch::Home ? _client.readHome(_server, home, stop)
                                                      : _client.readMedia(_server, media, stop);
    if (error == DeviceError::Stopped) {
        return;
    }
    _polledAt = millis();
    _pollEvery = watching == Watch::Home ? config::kHomePollMs : config::kMediaPollMs;
    if (error != DeviceError::None && error != _lastError) {
        Serial.printf("DEVICES: reading failed, %s\n", errorName(error));
        if (error == DeviceError::NoServer) {
            _network.retry();  // Checks the server now, so the Wi-Fi symbol agrees
        }
    }
    _lastError = error;
    {
        Lock lock(_lock);
        _readingNew = true;
        _readingOf = watching;
        _readingSeen = seen;
        _readingError = error;
        _readHome = home;
        _readMedia = media;
    }
    if (watching == Watch::Media && error == DeviceError::None && media.song != _song) {
        _song = media.song;
        _lyricsRetry = false;
        if (_song != _lyricsFor) {
            // Frees the last song's lyrics before the next ones are fetched
            _lyricsFor = 0;
            publishLyrics(_song != 0 ? LyricsState::Loading : LyricsState::None, nullptr);
        }
    }
}

// Now and then while nothing else needs the task, so the weather is ready when its slide opens.
void DeviceService::pollWeather()
{
    const bool asked = _weatherAsked;
    _weatherAsked = false;
    const NetworkFeatures features = _network.status().features;
    if (!_network.online() || !features.known || !features.weather) {
        return;
    }
    const uint32_t waited = millis() - _weatherTriedAt;
    const bool good = _lastWeatherError == DeviceError::None && _lastWeather.usable(clock());
    const bool off = _lastWeatherError == DeviceError::NotConfigured;
    // The values just got too old, or it is past midnight. A press also asks again at once, unless
    // it was the weather service itself that failed.
    const bool now = !_weatherTried || (!good && _lastWeatherError == DeviceError::None) ||
                     (asked && !good && _lastWeatherError != DeviceError::Unavailable);
    if (!now && waited < (good || off ? config::kWeatherPollMs : config::kWeatherRetryMs)) {
        return;
    }
    Weather weather;
    _server = _network.config();
    DeviceError error = _client.readWeather(_server, weather, [this] {
        return _commandWaiting || _watch == Watch::Home || _watch == Watch::Media ||
               !_network.online();
    });
    if (error == DeviceError::Stopped) {
        return;  // Tried again as soon as there is time
    }
    if (error == DeviceError::None && !weather.usable(clock())) {
        error = DeviceError::Unavailable;  // Already too old when it came
    }
    if (error != DeviceError::None && error != _lastWeatherError) {
        Serial.printf("DEVICES: no weather, %s\n", errorName(error));
    }
    _weatherTried = true;
    _weatherTriedAt = millis();
    _lastWeatherError = error;
    if (error == DeviceError::None) {
        _lastWeather = weather;
    }
    Lock lock(_lock);
    _weatherNew = true;
    _weatherError = error;
    _readWeather = weather;
}

// Once for each song. Only a failure is tried again, after a while.
void DeviceService::fetchLyrics()
{
    if (_song == 0 || _song == _lyricsFor ||
        (_lyricsRetry && millis() - _lyricsTriedAt < config::kLyricsRetryMs)) {
        return;
    }
    const NetworkFeatures features = _network.status().features;
    if (features.known && !features.lyrics) {
        _lyricsFor = _song;
        publishLyrics(LyricsState::None, nullptr);
        return;
    }
    std::shared_ptr<Lyrics> lyrics = std::make_shared<Lyrics>();
    _server = _network.config();
    const DeviceError error = _client.readLyrics(_server, *lyrics, [this] {
        return interrupted(Watch::Media);
    });
    if (error == DeviceError::Stopped) {
        return;  // Asked again right after. The server remembers what it has found by then
    }
    _lyricsTriedAt = millis();
    if (error == DeviceError::None && lyrics->song != _song) {
        _pollEvery = 0;  // The song has changed meanwhile, so find out what plays now
        _lyricsRetry = true;
        return;
    }
    switch (error) {
        case DeviceError::None:
            _lyricsFor = _song;
            publishLyrics(LyricsState::Ready, lyrics);
            break;
        case DeviceError::NoLyrics:
        case DeviceError::NoSong:
            _lyricsFor = _song;
            publishLyrics(LyricsState::Missing, nullptr);
            break;
        case DeviceError::NotConfigured:
            _lyricsFor = _song;
            publishLyrics(LyricsState::None, nullptr);
            break;
        default:
            _lyricsRetry = true;
            publishLyrics(LyricsState::Failed, nullptr);
            Serial.printf("DEVICES: no lyrics, %s\n", errorName(error));
            break;
    }
}

void DeviceService::publishLyrics(LyricsState state, std::shared_ptr<const Lyrics> lyrics)
{
    Lock lock(_lock);
    _lyricsNew = true;
    _incomingState = state;
    _incomingLyrics = std::move(lyrics);
}
