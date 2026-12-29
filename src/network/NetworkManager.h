// Wi-Fi, the server connection and the task for everything that waits on the network. Other
// code hands it jobs and reads its status; nothing here blocks the main loop.
#pragma once

#include <Arduino.h>

#include "network/BackendClient.h"
#include "network/NetworkConfig.h"
#include "services/AssistantError.h"

struct NetworkStatus {
    // None while everything works. Shown as it is, so it's always the first thing to fix.
    AssistantError problem = AssistantError::NotSetUp;
    bool wifi = false;
    bool serverChecked = false;  // False until the first answer from the server
    uint32_t serverCheckedAt = 0;  // When the last check ended, also a failed one
    bool modelLoaded = true;
    const char* wifiProblem = nullptr;
    int signalDbm = 0;
    char address[16] = "";
    char serverVersion[16] = "";
    NetworkFeatures features;  // From the last successful check
};

class NetworkManager {
public:
    // Runs in the network task.
    using Job = void (*)(void* owner, uint32_t ticket);

    bool begin();
    NetworkStatus status() const;
    NetworkConfig config() const;

    void configure(const NetworkConfig& config);  // Saves it and connects again
    void forget() { configure(NetworkConfig()); }
    void retry();  // Doesn't wait for the next scheduled attempt

    bool submit(Job job, void* owner, uint32_t ticket);

    bool online() const;

    // Network task only
    BackendClient& backend() { return _backend; }
    const NetworkConfig& activeConfig() const { return _active; }
    void reportProblem(AssistantError problem);  // A job found out before the next check

private:
    struct Message {
        Job job;
        void* owner;
        uint32_t ticket;
    };
    static void taskEntry(void* self);
    void run();
    void updateWifi(uint32_t now);
    void checkServer(uint32_t now);
    void setProblem(AssistantError problem);

    BackendClient _backend;
    QueueHandle_t _queue = nullptr;
    SemaphoreHandle_t _lock = nullptr;  // Guards _config and _status
    NetworkConfig _config;
    NetworkStatus _status;
    volatile bool _reconfigure = false;
    volatile bool _retry = false;
    volatile uint8_t _disconnectReason = 0;

    // Network task only
    NetworkConfig _active;
    bool _connected = false;
    bool _attempting = false;
    uint32_t _attemptAt = 0;
    uint32_t _checkedAt = 0;
    bool _checkDue = false;
};

const char* networkStateText(const NetworkStatus& status);
