// Everything that can stop the assistant from answering, with the words shown for it.
#pragma once

#include <stdint.h>

enum class AssistantError : uint8_t {
    None, NotSetUp, Connecting, NoWifi, ServerDown, BadToken, ServerBusy, ServerStarting, NoSpeech,
    AiDown, TimedOut, Stopped, Other
};

// Fits a toast: at most 26 characters.
inline const char* assistantErrorText(AssistantError error)
{
    switch (error) {
        case AssistantError::NotSetUp: return "WI-FI IS NOT SET UP";
        case AssistantError::Connecting: return "CONNECTING TO WI-FI";
        case AssistantError::NoWifi: return "NO WI-FI CONNECTION";
        case AssistantError::ServerDown: return "SERVER NOT REACHABLE";
        case AssistantError::BadToken: return "SERVER REFUSED THE TOKEN";
        case AssistantError::ServerBusy: return "SERVER IS BUSY";
        case AssistantError::ServerStarting: return "SERVER IS STARTING UP";
        case AssistantError::NoSpeech: return "I DIDN'T HEAR ANYTHING";
        case AssistantError::AiDown: return "AI MODEL NOT AVAILABLE";
        case AssistantError::TimedOut: return "NO ANSWER: TIMED OUT";
        default: return "ASSISTANT ERROR";
    }
}
