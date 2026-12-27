// The Wi-Fi and server details entered over USB. They are saved on the robot, never in the code.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct NetworkConfig {
    char ssid[33] = "";
    char password[64] = "";
    char host[64] = "";
    uint16_t port = 0;
    char token[129] = "";

    bool complete() const { return ssid[0] != '\0' && host[0] != '\0' && token[0] != '\0'; }
};

constexpr uint16_t kDefaultServerPort = 8010;

// Accepts HOST, HOST:PORT and http://HOST:PORT/. The outputs change only when it succeeds.
inline bool parseServerAddress(const char* text, char (&host)[64], uint16_t& port)
{
    if (strncmp(text, "http://", 7) == 0) {
        text += 7;
    }
    const size_t length = strspn(
        text, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_");
    if (length == 0 || length >= sizeof(host)) {
        return false;
    }
    unsigned long number = kDefaultServerPort;
    const char* rest = text + length;
    if (*rest == ':') {
        const size_t digits = strspn(rest + 1, "0123456789");
        number = strtoul(rest + 1, nullptr, 10);
        rest += 1 + digits;
        if (digits == 0 || digits > 5 || number == 0 || number > 65535) {
            return false;
        }
    }
    if (strcmp(rest, "") != 0 && strcmp(rest, "/") != 0) {
        return false;
    }
    memcpy(host, text, length);
    host[length] = '\0';
    port = static_cast<uint16_t>(number);
    return true;
}
