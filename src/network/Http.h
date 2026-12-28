// A small HTTP client on plain sockets. It blocks, so only the network task uses it, but it
// checks several times a second whether it should stop. One connection per request.
#pragma once

#include <functional>
#include <stddef.h>
#include <stdint.h>

namespace http {

enum class Error : uint8_t { None, Connect, Timeout, Lost, Stopped, BadReply };

struct Part {
    void* data = nullptr;
    size_t size = 0;
};

struct Request {
    const char* host = "";
    uint16_t port = 80;
    const char* method = "GET";
    const char* path = "/";
    const char* token = nullptr;        // Sent as a bearer token
    const char* contentType = nullptr;
    Part body[2];                       // Sent one after the other
    uint32_t replyTimeoutMs = 5000;     // Longest silence while waiting for the reply
    // Once the body is out, stop() is ignored: the reply is needed to clean up on the server.
    bool finishOnceSent = false;
};

struct Reply {
    Part into[2];       // Where the reply's body goes, filled one after the other
    int status = 0;
    size_t length = 0;  // Of the body
    int64_t date = 0;   // The server's clock, in seconds since 1970. 0 when it didn't say
};

using Stop = std::function<bool()>;

Error exchange(const Request& request, Reply& reply, const Stop& stop);

uint32_t clockMs();
void sleepMs(uint32_t ms);

}  // namespace http
