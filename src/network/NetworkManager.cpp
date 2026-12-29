#include "network/NetworkManager.h"

#include <Preferences.h>
#include <WiFi.h>

#include "config/AppConfig.h"

namespace {

constexpr char kStore[] = "network";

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

NetworkConfig loadConfig()
{
    NetworkConfig config;
    Preferences store;
    if (store.begin(kStore, true)) {
        store.getString("ssid", config.ssid, sizeof(config.ssid));
        store.getString("password", config.password, sizeof(config.password));
        store.getString("host", config.host, sizeof(config.host));
        config.port = store.getUShort("port", 0);
        store.getString("token", config.token, sizeof(config.token));
        store.end();
    }
    return config;
}

bool saveConfig(const NetworkConfig& config)
{
    Preferences store;
    if (!store.begin(kStore, false)) {
        return false;
    }
    store.clear();
    bool saved = true;
    if (config.complete()) {
        store.putString("password", config.password);  // May be empty
        saved = store.putString("ssid", config.ssid) > 0 &&
                store.putString("host", config.host) > 0 &&
                store.putUShort("port", config.port) > 0 &&
                store.putString("token", config.token) > 0;
    }
    store.end();
    return saved;
}

const char* explain(uint8_t reason)
{
    switch (reason) {
        case 0: return nullptr;
        case WIFI_REASON_NO_AP_FOUND: return "Network not found";
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE: return "Check the password";
        default: return "Connection failed";
    }
}

}  // namespace

const char* networkStateText(const NetworkStatus& status)
{
    switch (status.problem) {
        case AssistantError::None: return status.serverChecked ? "CONNECTED" : "CHECKING";
        case AssistantError::NotSetUp: return "NOT SET UP";
        case AssistantError::Connecting: return "CONNECTING";
        case AssistantError::NoWifi: return "NO WI-FI";
        case AssistantError::ServerDown: return "NOT REACHABLE";
        case AssistantError::BadToken: return "TOKEN REFUSED";
        case AssistantError::ServerStarting: return "STARTING UP";
        default: return "ERROR";
    }
}

bool NetworkManager::begin()
{
    _lock = xSemaphoreCreateMutex();
    _queue = xQueueCreate(4, sizeof(Message));
    if (_lock == nullptr || _queue == nullptr || !_backend.begin()) {
        return false;
    }
    _config = loadConfig();
    _reconfigure = true;
    // Below the audio task, so a download never interrupts the sound.
    return xTaskCreatePinnedToCore(taskEntry, "network", 10240, this, 2, nullptr, 0) == pdPASS;
}

NetworkStatus NetworkManager::status() const
{
    if (_lock == nullptr) {
        return NetworkStatus();
    }
    Lock lock(_lock);
    return _status;
}

NetworkConfig NetworkManager::config() const
{
    if (_lock == nullptr) {
        return NetworkConfig();
    }
    Lock lock(_lock);
    return _config;
}

void NetworkManager::configure(const NetworkConfig& config)
{
    if (_lock == nullptr) {
        return;
    }
    Serial.println(saveConfig(config) ? "NETWORK: saved" : "NETWORK ERROR: could not save");
    Lock lock(_lock);
    _config = config;
    _reconfigure = true;
}

void NetworkManager::retry() { _retry = true; }

bool NetworkManager::submit(Job job, void* owner, uint32_t ticket)
{
    const Message message = {job, owner, ticket};
    return _queue != nullptr && xQueueSend(_queue, &message, 0) == pdTRUE;
}

bool NetworkManager::online() const { return WiFi.status() == WL_CONNECTED; }

void NetworkManager::reportProblem(AssistantError problem)
{
    if (problem == AssistantError::ServerDown || problem == AssistantError::BadToken ||
        problem == AssistantError::ServerStarting) {
        setProblem(problem);
        _checkedAt = millis();
    }
}

void NetworkManager::setProblem(AssistantError problem)
{
    bool changed;
    NetworkStatus copy;
    {
        Lock lock(_lock);
        changed = _status.problem != problem;
        _status.problem = problem;
        copy = _status;
    }
    if (changed) {
        Serial.printf("NETWORK: %s\n", networkStateText(copy));
    }
}

void NetworkManager::taskEntry(void* self) { static_cast<NetworkManager*>(self)->run(); }

void NetworkManager::run()
{
    WiFi.persistent(false);  // The details are in our own store
    WiFi.setHostname("bunker-droid");
    WiFi.onEvent(
        [this](WiFiEvent_t, WiFiEventInfo_t info) {
            const uint8_t reason = info.wifi_sta_disconnected.reason;
            if (reason != WIFI_REASON_ASSOC_LEAVE) {  // Our own disconnect
                _disconnectReason = reason;
            }
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    for (;;) {
        Message message;
        const bool work = xQueueReceive(_queue, &message, pdMS_TO_TICKS(200)) == pdTRUE;
        updateWifi(millis());
        if (work) {
            if (_connected) {
                WiFi.setSleep(false);  // Faster while a request runs
            }
            message.job(message.owner, message.ticket);
            if (_connected) {
                WiFi.setSleep(true);
            }
        } else {
            checkServer(millis());
        }
    }
}

void NetworkManager::updateWifi(uint32_t now)
{
    if (_reconfigure) {
        {
            Lock lock(_lock);
            _reconfigure = false;
            _active = _config;
            _status = NetworkStatus();
        }
        _connected = _attempting = false;
        if (!_active.complete()) {
            if (WiFi.getMode() != WIFI_OFF) {
                WiFi.disconnect(true);
            }
            return;
        }
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(false);  // Retried here, at a pace that leaves the radio calm
        _attemptAt = now - config::kWifiRetryMs;
    }
    if (!_active.complete()) {
        return;
    }

    if (online()) {
        if (!_connected) {
            _connected = true;
            _attempting = false;
            _checkDue = true;
            Lock lock(_lock);
            _status.wifi = true;
            _status.wifiProblem = nullptr;
            _status.serverChecked = false;
            _status.problem = AssistantError::None;
            snprintf(_status.address, sizeof(_status.address), "%s",
                     WiFi.localIP().toString().c_str());
        }
        if (_retry) {
            _retry = false;
            _checkDue = true;
        }
        Lock lock(_lock);
        _status.signalDbm = WiFi.RSSI();
        return;
    }

    const uint8_t reason = _disconnectReason;
    const bool lost = _connected;
    if (lost) {
        _connected = false;
        Lock lock(_lock);
        _status.wifi = false;
        _status.address[0] = '\0';
    }
    if (_attempting && (reason != 0 || now - _attemptAt >= config::kWifiRetryMs)) {
        _attempting = false;
        {
            Lock lock(_lock);
            _status.wifiProblem = reason != 0 ? explain(reason) : "No answer from the router";
        }
        setProblem(AssistantError::NoWifi);
    }
    if (lost || _retry || (!_attempting && now - _attemptAt >= config::kWifiRetryMs)) {
        _retry = false;
        _attempting = true;
        _attemptAt = now;
        bool first;
        {
            Lock lock(_lock);
            first = _status.wifiProblem == nullptr;
        }
        if (first) {
            setProblem(AssistantError::Connecting);
        }
        WiFi.disconnect();
        _disconnectReason = 0;
        WiFi.begin(_active.ssid, _active.password[0] != '\0' ? _active.password : nullptr);
    }
}

void NetworkManager::checkServer(uint32_t now)
{
    if (!_connected) {
        return;
    }
    AssistantError before;
    {
        Lock lock(_lock);
        before = _status.problem;
    }
    const uint32_t every =
        before == AssistantError::None ? config::kServerCheckMs : config::kServerRetryMs;
    if (!_checkDue && now - _checkedAt < every) {
        return;
    }
    const ServerCheck result = _backend.check(_active, [this] {
        return _reconfigure || !online() || uxQueueMessagesWaiting(_queue) > 0;
    });
    if (result.error == AssistantError::Stopped) {
        return;  // Tried again after whatever was more urgent
    }
    _checkDue = false;
    _checkedAt = millis();
    bool first;
    {
        Lock lock(_lock);
        first = result.error == AssistantError::None && !_status.serverChecked;
        _status.serverCheckedAt = _checkedAt;
        _status.serverChecked = _status.serverChecked || result.error == AssistantError::None;
        if (result.features.known) {
            _status.features = result.features;
        }
        if (result.version[0] != '\0') {
            _status.modelLoaded = result.modelLoaded;
            memcpy(_status.serverVersion, result.version, sizeof(_status.serverVersion));
        }
    }
    setProblem(result.error);
    if (first && before == AssistantError::None) {
        Serial.printf("NETWORK: CONNECTED, server %s\n", result.version);
    }
}
