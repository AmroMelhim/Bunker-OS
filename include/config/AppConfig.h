// Tunable values. Timings are in milliseconds.
#pragma once

#include <stdint.h>

namespace config {

constexpr char kVersion[] = "0.8.0";

// Input
constexpr uint32_t kInputPollMs = 5;
constexpr uint32_t kDebounceMs = 25;
constexpr uint32_t kLongPressMs = 700;
constexpr bool kEncoderReversed = false;
constexpr int kEncoderStepsPerEvent = 1;  // Raise to make the knob less sensitive

// Display
constexpr uint32_t kFrameMs = 33;
constexpr uint32_t kIdleRefreshMs = 500;
constexpr uint32_t kToastMs = 1800;
constexpr uint32_t kSlideMs = 220;      // From one slide of the home screen to the next
constexpr uint32_t kSlideDotsMs = 1400;

// Audio
constexpr uint32_t kSampleRate = 16000;
constexpr uint32_t kMaxRecordingSeconds = 10;
constexpr uint32_t kMinRecordingMs = 100;  // After the trim below
// Cut from the end of a recording when the button is released. The microphone hears the button's
// click, and the release is only confirmed a moment after it.
constexpr uint32_t kReleaseTrimMs = 120;
constexpr int kVolumeStep = 10;
constexpr int kVolumeSegments = 100 / kVolumeStep;
constexpr float kMaxOutputLevel = 0.85f;  // Full volume. The speaker distorts above this
constexpr uint32_t kMaxReplySeconds = 20;  // The server sends no more than this
constexpr uint32_t kAssistantTimeoutMs = 30000;
constexpr uint32_t kModelLoadTimeoutMs = 100000;  // While the server still loads its AI model
constexpr uint32_t kNotesSeconds = 180;  // Recording time shared by all notes, 32 KB a second
constexpr uint32_t kVolumeOverlayMs = 1500;

// Network
constexpr uint32_t kWifiRetryMs = 15000;
constexpr uint32_t kServerCheckMs = 30000;       // While everything works
constexpr uint32_t kServerRetryMs = 10000;       // While it doesn't
constexpr uint32_t kStatusCheckMs = 5000;        // While the status page is open
constexpr uint32_t kAnswerPollMs = 350;

// Home and music
constexpr uint32_t kHomePollMs = 5000;           // Only while the screen that shows it is open
constexpr uint32_t kMediaPollMs = 3000;
constexpr uint32_t kReadAfterCommandMs = 2000;   // Devices take a moment to follow
constexpr uint32_t kReadingFreshMs = 10000;     // Shown at once when its screen opens again
constexpr uint32_t kMusicControlsMs = 3500;     // Then the controls leave the screen to the face
constexpr int kMusicVolumeStep = 5;
constexpr uint32_t kMusicVolumeSendMs = 250;    // After the last turn, so the server gets one value
constexpr int kMusicVolumeGuess = 20;  // Where the bar starts while the speaker's volume isn't known
constexpr uint32_t kLyricsRetryMs = 20000;       // After the lyrics service failed
// Moves the lyrics against the music. Raise it if the lines come too late, lower it (it may be
// negative) if they come too early.
constexpr int kLyricsOffsetMs = 0;

// Weather
constexpr uint32_t kWeatherReplyMs = 8000;       // The server itself waits up to 5 seconds
constexpr uint32_t kWeatherPollMs = 15 * 60000;  // The server has nothing newer before that
constexpr uint32_t kWeatherRetryMs = 60000;
constexpr int kWeatherKeepSeconds = 3 * 3600;    // Then it is too old to show
constexpr int kWeatherOldSeconds = 30 * 60;      // From here on the screen shows its age
// Local time minus UTC in hours, in winter and in summer. Only used to notice midnight: a new day
// in either of them counts.
constexpr int kUtcOffsets[] = {2, 3};

// Alerts for finished timers
constexpr int kAlertChimes = 20;  // Then the alert stays on the screen in silence
constexpr uint32_t kAlertChimeEveryMs = 3000;
constexpr uint32_t kAlertGuardMs = 500;  // Ignores presses right after it appears

// Settings
constexpr uint32_t kSaveDelayMs = 1500;
constexpr int kMinBrightness = 10;
constexpr int kSleepBrightness = 20;  // While the robot sleeps
constexpr int kBrightnessStep = 10;

// Power. The battery is not fitted yet, so the percentage is a fixed placeholder.
constexpr bool kBatteryFitted = false;
constexpr int kBatteryPlaceholderPercent = 75;
constexpr int kLowBatteryPercent = 15;
// USB puts about 4.7 V on the sensed rail. A full battery reaches 4.2 V at most.
constexpr int kUsbPresentMv = 4350;
constexpr int kUsbAbsentMv = 4280;

}  // namespace config
