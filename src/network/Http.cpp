#include "network/Http.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "network/Timestamps.h"

namespace http {

namespace {

constexpr uint32_t kConnectTimeoutMs = 4000;
constexpr uint32_t kSendTimeoutMs = 5000;  // Longest pause while sending
constexpr uint32_t kSliceMs = 50;          // Between two calls to stop()
constexpr size_t kSendChunk = 4096;

#ifdef MSG_NOSIGNAL
constexpr int kSendFlags = MSG_NOSIGNAL;
#else
constexpr int kSendFlags = 0;
#endif

class Socket {
public:
    ~Socket()
    {
        if (_fd >= 0) {
            close(_fd);
        }
    }

    Error connectTo(const char* host, uint16_t port, const Stop& stop)
    {
        char service[8];
        snprintf(service, sizeof(service), "%u", static_cast<unsigned>(port));
        addrinfo hints = {};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* found = nullptr;
        if (getaddrinfo(host, service, &hints, &found) != 0 || found == nullptr) {
            return Error::Connect;
        }
        _fd = socket(AF_INET, SOCK_STREAM, 0);
        if (_fd < 0) {
            freeaddrinfo(found);
            return Error::Connect;
        }
        fcntl(_fd, F_SETFL, fcntl(_fd, F_GETFL, 0) | O_NONBLOCK);
        const int result = connect(_fd, found->ai_addr, found->ai_addrlen);
        const int problem = errno;
        freeaddrinfo(found);
        if (result == 0) {
            return Error::None;
        }
        if (problem != EINPROGRESS) {
            return Error::Connect;
        }
        const Error error = wait(true, kConnectTimeoutMs, stop);
        if (error != Error::None) {
            return error == Error::Stopped ? error : Error::Connect;
        }
        int status = 0;
        socklen_t size = sizeof(status);
        getsockopt(_fd, SOL_SOCKET, SO_ERROR, &status, &size);
        return status == 0 ? Error::None : Error::Connect;
    }

    Error sendAll(const void* data, size_t size, const Stop& stop)
    {
        const char* next = static_cast<const char*>(data);
        while (size > 0) {
            if (stop()) {
                return Error::Stopped;
            }
            const ssize_t sent = send(_fd, next, size < kSendChunk ? size : kSendChunk, kSendFlags);
            if (sent > 0) {
                next += sent;
                size -= sent;
            } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                const Error error = wait(true, kSendTimeoutMs, stop);
                if (error != Error::None) {
                    return error;
                }
            } else {
                return Error::Lost;
            }
        }
        return Error::None;
    }

    // received stays 0 when the server has closed the connection.
    Error receive(void* data, size_t size, size_t& received, uint32_t timeoutMs, const Stop& stop)
    {
        received = 0;
        for (;;) {
            if (stop()) {
                return Error::Stopped;
            }
            const ssize_t got = recv(_fd, data, size, 0);
            if (got >= 0) {
                received = got;
                return Error::None;
            }
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                return Error::Lost;
            }
            const Error error = wait(false, timeoutMs, stop);
            if (error != Error::None) {
                return error;
            }
        }
    }

private:
    Error wait(bool writing, uint32_t timeoutMs, const Stop& stop)
    {
        const uint32_t started = clockMs();
        for (;;) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(_fd, &set);
            timeval slice = {};
            slice.tv_usec = kSliceMs * 1000;
            const int ready = select(_fd + 1, writing ? nullptr : &set, writing ? &set : nullptr,
                                     nullptr, &slice);
            if (ready > 0) {
                return Error::None;
            }
            if (ready < 0 && errno != EINTR) {
                return Error::Lost;
            }
            if (stop()) {
                return Error::Stopped;
            }
            if (clockMs() - started >= timeoutMs) {
                return Error::Timeout;
            }
        }
    }

    int _fd = -1;
};

// Copies one piece of the body to its place. The caller has checked that it fits.
void store(Reply& reply, size_t offset, const char* data, size_t size)
{
    if (offset < reply.into[0].size) {
        const size_t room = reply.into[0].size - offset;
        const size_t part = size < room ? size : room;
        memcpy(static_cast<char*>(reply.into[0].data) + offset, data, part);
        offset += part;
        data += part;
        size -= part;
    }
    if (size > 0) {
        memcpy(static_cast<char*>(reply.into[1].data) + offset - reply.into[0].size, data, size);
    }
}

Error readReply(Socket& socket, Reply& reply, uint32_t timeoutMs, const Stop& stop)
{
    char head[1025];
    size_t held = 0;
    char* end = nullptr;
    while (end == nullptr) {
        if (held == sizeof(head) - 1) {
            return Error::BadReply;
        }
        size_t got = 0;
        const Error error =
            socket.receive(head + held, sizeof(head) - 1 - held, got, timeoutMs, stop);
        if (error != Error::None) {
            return error;
        }
        if (got == 0) {
            return Error::Lost;
        }
        held += got;
        head[held] = '\0';
        end = strstr(head, "\r\n\r\n");
    }
    *end = '\0';
    if (sscanf(head, "HTTP/1.%*d %d", &reply.status) != 1) {
        return Error::BadReply;
    }
    bool lengthKnown = false;
    for (char* line = strstr(head, "\r\n"); line != nullptr; line = strstr(line, "\r\n")) {
        line += 2;
        if (strncasecmp(line, "content-length:", 15) == 0) {
            reply.length = strtoul(line + 15, nullptr, 10);
            lengthKnown = true;
        } else if (strncasecmp(line, "date:", 5) == 0) {
            reply.date = parseHttpDate(line + 5);
        }
    }
    if (!lengthKnown || reply.length > reply.into[0].size + reply.into[1].size) {
        return Error::BadReply;
    }

    const char* body = end + 4;
    size_t done = head + held - body;
    if (done > reply.length) {
        return Error::BadReply;
    }
    store(reply, 0, body, done);
    while (done < reply.length) {
        const bool first = done < reply.into[0].size;
        const Part& part = reply.into[first ? 0 : 1];
        const size_t offset = first ? done : done - reply.into[0].size;
        const size_t room = part.size - offset;
        const size_t missing = reply.length - done;
        size_t got = 0;
        const Error error = socket.receive(static_cast<char*>(part.data) + offset,
                                           missing < room ? missing : room, got, timeoutMs, stop);
        if (error != Error::None) {
            return error;
        }
        if (got == 0) {
            return Error::Lost;
        }
        done += got;
    }
    return Error::None;
}

}  // namespace

uint32_t clockMs()
{
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<uint32_t>(static_cast<uint64_t>(now.tv_sec) * 1000 + now.tv_nsec / 1000000);
}

void sleepMs(uint32_t ms) { usleep(ms * 1000); }

Error exchange(const Request& request, Reply& reply, const Stop& stop)
{
    reply.status = 0;
    reply.length = 0;
    reply.date = 0;
    Socket socket;
    Error error = socket.connectTo(request.host, request.port, stop);
    if (error != Error::None) {
        return error;
    }

    char head[512];
    int used = snprintf(head, sizeof(head),
                        "%s %s HTTP/1.1\r\nHost: %s:%u\r\nConnection: close\r\n", request.method,
                        request.path, request.host, static_cast<unsigned>(request.port));
    auto add = [&](const char* name, const char* value) {
        if (used > 0 && used < static_cast<int>(sizeof(head))) {
            used += snprintf(head + used, sizeof(head) - used, "%s%s\r\n", name, value);
        }
    };
    if (request.token != nullptr) {
        add("Authorization: Bearer ", request.token);
    }
    if (request.contentType != nullptr) {
        add("Content-Type: ", request.contentType);
    }
    if (strcmp(request.method, "GET") != 0) {
        char length[12];
        snprintf(length, sizeof(length), "%u",
                 static_cast<unsigned>(request.body[0].size + request.body[1].size));
        add("Content-Length: ", length);
    }
    add("", "");
    if (used >= static_cast<int>(sizeof(head))) {
        return Error::BadReply;
    }

    error = socket.sendAll(head, used, stop);
    for (const Part& part : request.body) {
        if (error == Error::None) {
            error = socket.sendAll(part.data, part.size, stop);
        }
    }
    // A server that refuses an upload may answer and close before it has read everything, so
    // look for its answer even after a failed send.
    if (error != Error::None && error != Error::Lost) {
        return error;
    }
    const Stop never = [] { return false; };
    return readReply(socket, reply, request.replyTimeoutMs, request.finishOnceSent ? never : stop);
}

}  // namespace http
