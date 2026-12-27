// The conversation in the serial monitor that sets up Wi-Fi and the server. Hardware-independent:
// characters go in through feed(), text comes out through the print function.
#pragma once

#include <functional>
#include <stdio.h>
#include <string.h>

#include "network/NetworkConfig.h"

class SetupDialog {
public:
    enum class Action : uint8_t { None, Save, Forget, Status };
    using Print = std::function<void(const char*)>;

    explicit SetupDialog(Print print) : _print(print) {}

    // current is what is saved now. After Save, result() holds the new values.
    Action feed(char c, const NetworkConfig& current)
    {
        const bool afterReturn = _afterReturn;
        _afterReturn = c == '\r';
        if (c == '\n' && afterReturn) {
            return Action::None;  // Second half of a Windows line ending
        }
        if (c == '\r' || c == '\n') {
            _print("\r\n");
            _line[_length] = '\0';
            const Action action = _question == Question::None ? command(current) : answer();
            _length = 0;
            memset(_line, 0, sizeof(_line));
            return action;
        }
        if (c == '\b' || c == 0x7F) {
            if (_length > 0) {
                --_length;
                _print("\b \b");
            }
        } else if (static_cast<unsigned char>(c) >= ' ' && _length < sizeof(_line) - 1) {
            _line[_length++] = c;
            const char echo[] = {secret() ? '*' : c, '\0'};
            _print(echo);
        }
        return Action::None;
    }

    const NetworkConfig& result() const { return _new; }

private:
    enum class Question : uint8_t { None, Ssid, Password, Server, Token };

    bool secret() const { return _question == Question::Password || _question == Question::Token; }

    void trim()
    {
        while (_length > 0 && _line[_length - 1] == ' ') {
            _line[--_length] = '\0';
        }
        const size_t spaces = strspn(_line, " ");
        _length -= spaces;
        memmove(_line, _line + spaces, _length + 1);
    }

    Action command(const NetworkConfig& current)
    {
        trim();
        if (strcmp(_line, "setup") == 0) {
            _new = current;
            _networkChanged = false;
            _print("Nothing is saved until the last question. Enter keeps the saved value.\r\n");
            ask(Question::Ssid);
        } else if (strcmp(_line, "status") == 0) {
            return Action::Status;
        } else if (strcmp(_line, "forget") == 0) {
            return Action::Forget;
        } else if (_length > 0) {
            _print("Commands:\r\n"
                   "  setup   enter the Wi-Fi and server details\r\n"
                   "  status  show the connection\r\n"
                   "  forget  erase the saved details\r\n");
        }
        return Action::None;
    }

    void ask(Question question)
    {
        _question = question;
        char text[128];
        switch (question) {
            case Question::Ssid:
                snprintf(text, sizeof(text), "Wi-Fi name (2.4 GHz)%s%s%s: ",
                         _new.ssid[0] ? " [" : "", _new.ssid, _new.ssid[0] ? "]" : "");
                break;
            case Question::Password:
                snprintf(text, sizeof(text), "Wi-Fi password%s: ",
                         _networkChanged ? " (Enter if it has none)" : " [saved]");
                break;
            case Question::Server:
                if (_new.host[0] != '\0') {
                    snprintf(text, sizeof(text), "Server address [%s:%u]: ", _new.host, _new.port);
                } else {
                    snprintf(text, sizeof(text), "Server address, such as 192.168.1.50:8010: ");
                }
                break;
            case Question::Token:
                snprintf(text, sizeof(text), "Server token%s: ", _new.token[0] ? " [saved]" : "");
                break;
            case Question::None:
                return;
        }
        _print(text);
    }

    void refuse(const char* reason)
    {
        _print(reason);
        _print("\r\n");
        ask(_question);
    }

    Action answer()
    {
        if (_question != Question::Password) {
            trim();
        }
        const bool empty = _length == 0;
        switch (_question) {
            case Question::Ssid:
                if (empty ? _new.ssid[0] == '\0' : _length >= sizeof(_new.ssid)) {
                    refuse("The name must have 1 to 32 characters.");
                    break;
                }
                if (!empty && strcmp(_line, _new.ssid) != 0) {
                    strcpy(_new.ssid, _line);
                    _new.password[0] = '\0';
                    _networkChanged = true;
                }
                ask(Question::Password);
                break;
            case Question::Password:
                if (!empty && (_length < 8 || _length >= sizeof(_new.password))) {
                    refuse("A Wi-Fi password has 8 to 63 characters.");
                    break;
                }
                if (!empty) {
                    strcpy(_new.password, _line);
                }
                ask(Question::Server);
                break;
            case Question::Server:
                if (empty ? _new.host[0] == '\0'
                          : !parseServerAddress(_line, _new.host, _new.port)) {
                    refuse("Type an address and port, such as 192.168.1.50:8010.");
                    break;
                }
                ask(Question::Token);
                break;
            case Question::Token:
                if (empty ? _new.token[0] == '\0'
                          : _length < 24 || _length >= sizeof(_new.token) ||
                                strchr(_line, ' ') != nullptr) {
                    refuse("The token has at least 24 characters and no spaces.");
                    break;
                }
                if (!empty) {
                    strcpy(_new.token, _line);
                }
                _question = Question::None;
                return Action::Save;
            case Question::None:
                break;
        }
        return Action::None;
    }

    Print _print;
    NetworkConfig _new;
    Question _question = Question::None;
    char _line[160] = "";
    size_t _length = 0;
    bool _afterReturn = false;
    bool _networkChanged = false;
};
