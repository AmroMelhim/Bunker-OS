#include "screens/SlideshowScreen.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "esp_heap_caps.h"
#include "face/Moods.h"
#include "screens/LauncherScreen.h"
#include "screens/SmartHomeScreens.h"
#include "screens/WeatherScreen.h"
#include "ui/Ui.h"

using namespace theme;

namespace {

// The apps behind the slides. The face has the status page instead.
const char* const kAppIds[] = {nullptr, "smart_home", "weather", "calendar",
                               "notes", "focus",      "music"};

// ---- The boxes of the status page ----

struct Check {
    enum State { Good, Bad, Unknown };  // Unknown also covers what doesn't matter now
    State state;
    char text[14];
};

Check makeCheck(Check::State state, const char* text)
{
    Check check;
    check.state = state;
    snprintf(check.text, sizeof(check.text), "%s", text);
    return check;
}

Check checkWifi(const NetworkStatus& status)
{
    if (status.problem == AssistantError::NotSetUp) return makeCheck(Check::Bad, "NOT SET UP");
    if (status.wifi) {
        return makeCheck(Check::Good, status.signalDbm >= -60   ? "STRONG"
                                      : status.signalDbm >= -72 ? "GOOD"
                                                                : "WEAK");
    }
    return status.problem == AssistantError::Connecting ? makeCheck(Check::Unknown, "WAIT...")
                                                        : makeCheck(Check::Bad, "OFF");
}

Check checkServer(const NetworkStatus& status, bool fresh)
{
    if (!status.wifi) return makeCheck(Check::Unknown, "-");  // Can't be known without Wi-Fi
    switch (status.problem) {
        case AssistantError::None:
            return status.serverChecked && fresh ? makeCheck(Check::Good, "UP")
                                                 : makeCheck(Check::Unknown, "WAIT...");
        case AssistantError::Connecting: return makeCheck(Check::Unknown, "WAIT...");
        case AssistantError::BadToken: return makeCheck(Check::Bad, "REFUSED");
        case AssistantError::ServerStarting: return makeCheck(Check::Bad, "STARTING");
        case AssistantError::ServerDown: return makeCheck(Check::Bad, "DOWN");
        default: return makeCheck(Check::Bad, "ERROR");
    }
}

Check checkUsb(const PowerManager& power)
{
    return power.usbPresent() ? makeCheck(Check::Good, "ON")
                              : makeCheck(Check::Unknown, "OFF");
}

// Never shows the placeholder: this page is for finding out what is really going on.
Check checkBattery(const PowerManager& power)
{
    if (!config::kBatteryFitted) return makeCheck(Check::Unknown, "NONE");
    if (power.batteryIsPlaceholder()) return makeCheck(Check::Unknown, "ON USB");
    char text[8];
    snprintf(text, sizeof(text), "%d%%", power.batteryPercent());
    return makeCheck(power.batteryPercent() <= config::kLowBatteryPercent ? Check::Bad : Check::Good,
                     text);
}

void checkIcon(Canvas& c, int which, int cx, int cy, uint16_t colour)
{
    if (which == 0) {
        ui::wifiSymbol(c, cx, cy + 11, 1.6f, colour);
    } else if (which == 1) {
        ui::icon(c, ui::Icon::Server, cx, cy, 1.0f, colour, kPanel);
    } else if (which == 2) {
        // A plug with its cable
        c.fillRect(cx - 7, cy - 13, 3, 8, colour);
        c.fillRect(cx + 5, cy - 13, 3, 8, colour);
        c.fillRect(cx - 11, cy - 5, 23, 9, colour);
        c.fillRect(cx - 7, cy + 4, 15, 4, colour);
        c.fillRect(cx - 1, cy + 8, 3, 6, colour);
    } else {
        c.fillRect(cx - 16, cy - 8, 30, 17, colour);
        c.fillRect(cx + 14, cy - 3, 3, 7, colour);
        c.fillRect(cx - 14, cy - 6, 26, 13, kPanel);
        const int percent = os().power.batteryIsPlaceholder() ? 0 : os().power.batteryPercent();
        c.fillRect(cx - 12, cy - 4, 22 * percent / 100, 9, colour);
    }
}

}  // namespace

bool SlideshowScreen::shown(int slide)
{
    const AppInfo* app = slide == kAssistant ? nullptr : os().apps.find(kAppIds[slide]);
    return slide == kAssistant || (app != nullptr && app->visible());
}

int SlideshowScreen::next(int slide, int step)
{
    do {
        slide = (slide + step + kSlideCount) % kSlideCount;
    } while (!shown(slide));
    return slide;
}

// The slides form a circle. The bar cuts it open opposite the face, which puts that in the middle.
int SlideshowScreen::leftmost(int& count)
{
    count = 0;
    for (int slide = 0; slide < kSlideCount; ++slide) {
        count += shown(slide) ? 1 : 0;
    }
    int slide = kAssistant;
    for (int i = (count - 1) / 2; i > 0; --i) {
        slide = next(slide, -1);
    }
    return slide;
}

// The way the bar shows it: from the left half the face comes in from the right.
void SlideshowScreen::backToFace()
{
    int count = 0;
    int slide = leftmost(count);
    while (slide != _slide && slide != kAssistant) {
        slide = next(slide, 1);
    }
    slideTo(kAssistant, slide == _slide ? 1 : -1);
}

void SlideshowScreen::watch() const
{
    os().devices.watch(_slide == kHome      ? DeviceService::Watch::Home
                       : _slide == kWeather ? DeviceService::Watch::Weather
                                            : DeviceService::Watch::Nothing);
}

void SlideshowScreen::onResume()
{
    watch();
    if (_showStatus) {
        openStatus();
    }
}

// The regular checks are far apart, so the page asks for its own.
void SlideshowScreen::openStatus()
{
    _showStatus = true;
    _statusSince = _statusAskedAt = millis();
    if (os().network.status().wifi) {  // Without Wi-Fi this would only restart the attempt
        os().network.retry();
    }
}

void SlideshowScreen::onHome()
{
    if (_slide != kAssistant) {
        backToFace();
    }
    _showStatus = false;
}

// The canvas still holds the last picture, so that is the one to slide out.
void SlideshowScreen::slideTo(int slide, int direction)
{
    constexpr size_t kSize = kWidth * kHeight * sizeof(uint16_t);
    if (_before == nullptr) {
        _before = static_cast<uint16_t*>(heap_caps_malloc(kSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    const void* canvas = os().display.canvas().getPointer();
    if (_before != nullptr && canvas != nullptr) {
        memcpy(_before, canvas, kSize);
        _direction = direction;
    }
    _slide = slide;
    _showStatus = false;
    _turned = true;
    _turnedAt = millis();
    watch();
}

void SlideshowScreen::turn(int step)
{
    slideTo(next(_slide, step), step);
    os().sound(Tone::Move);
}

// There is nothing to go back to, so the robot reacts to being poked.
void SlideshowScreen::poke()
{
    const uint32_t now = millis();
    _pokes = now - _pokedAt < 2500 ? _pokes + 1 : 1;
    _pokedAt = now;
    os().face.react(_pokes >= 3 ? Expression::Annoyed : Expression::Surprised,
                    _pokes >= 3 ? 2500 : 1200);
    os().sound(_pokes >= 3 ? Tone::Error : Tone::Adjust);
}

bool SlideshowScreen::onInput(InputEvent event)
{
    if (_slide == kFocus && event == InputEvent::ConfirmPressed) {
        // The app looks the same, so the press that opens it also starts or pauses.
        _focus.onInput(event);
        os().screens.push(os().apps.find(kAppIds[_slide])->open());
        return true;
    }
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            turn(event == InputEvent::EncoderRight ? 1 : -1);
            return true;
        case InputEvent::ConfirmPressed:
            os().sound(Tone::Select);
            if (_slide == kAssistant) {
                if (_showStatus) {
                    _showStatus = false;
                } else {
                    openStatus();
                }
            } else {
                os().screens.push(os().apps.find(kAppIds[_slide])->open());
            }
            return true;
        case InputEvent::ActionPressed:
            os().sound(Tone::Select);
            os().screens.push(std::unique_ptr<Screen>(new LauncherScreen()));
            return true;
        case InputEvent::BackPressed:
            if (_showStatus) {
                _showStatus = false;
                os().sound(Tone::Back);
            } else if (_slide != kAssistant) {
                os().sound(Tone::Back);
                backToFace();
            } else {
                poke();
            }
            return true;
        default:
            return false;
    }
}

void SlideshowScreen::update(uint32_t now)
{
    if (!shown(_slide)) {
        slideTo(kAssistant, -1);  // The server has just switched it off
    }
    if (_slide == kFocus) {
        _focus.update(now);
    }
    if (_showStatus && now - _statusAskedAt >= config::kStatusCheckMs) {
        _statusAskedAt = now;
        if (os().network.status().wifi) {
            os().network.retry();
        }
    }
    if (_direction != 0 && now - _turnedAt >= config::kSlideMs) {
        _direction = 0;
        os().screens.invalidate();
    }
    if (_turned && now - _turnedAt >= config::kSlideDotsMs) {
        _turned = false;
        os().screens.invalidate();
    }
}

bool SlideshowScreen::animated() const { return _direction != 0 || _slide == kHome; }

Expression SlideshowScreen::face() const
{
    switch (_slide) {
        case kAssistant: {
            const FocusTimers& timers = os().timers;
            if (timers.session().state() != ClockState::Running) {
                return Expression::Count;
            }
            return timers.focusing() ? moods::focusing() : moods::resting();
        }
        case kWeather: return WeatherScreen::mood();
        case kCalendar: return Expression::Planning;
        case kNotes: return Expression::Writing;
        case kFocus: return _focus.face();
        case kMusic: return moods::music();
        default: return Expression::Count;
    }
}

void SlideshowScreen::render(Canvas& c)
{
    renderSlide(c);

    uint16_t* pixels = static_cast<uint16_t*>(c.getPointer());
    const uint32_t passed = millis() - _turnedAt;
    if (_direction != 0 && passed < config::kSlideMs && pixels != nullptr) {
        // Fast at first, then slower
        const float left = 1.0f - static_cast<float>(passed) / config::kSlideMs;
        const int shift = constrain(static_cast<int>(kWidth * left * left), 0, kWidth);
        const int kept = kWidth - shift;
        for (int y = 0; y < kHeight; ++y) {
            uint16_t* row = pixels + y * kWidth;
            const uint16_t* old = _before + y * kWidth;
            if (_direction > 0) {
                memmove(row + shift, row, kept * sizeof(uint16_t));
                memcpy(row, old + kept, shift * sizeof(uint16_t));
            } else {
                memmove(row, row + shift, kept * sizeof(uint16_t));
                memcpy(row + kept, old, shift * sizeof(uint16_t));
            }
        }
    }
    if (_turned) {
        renderDots(c);
    }
}

void SlideshowScreen::renderDots(Canvas& c) const
{
    int count = 0;
    int slide = leftmost(count);
    int x = (kWidth - (count * 9 + 9)) / 2;
    c.fillRect(x - 4, 163, count * 9 + 13, 7, kBackground);
    for (int i = 0; i < count; ++i) {
        const int width = slide == _slide ? 14 : 5;
        // The face stays a little brighter, so the middle is easy to find
        c.fillRect(x, 165, width, 4,
                   slide == _slide ? kOrange : slide == kAssistant ? kTextDim : kBorder);
        x += width + 4;
        slide = next(slide, 1);
    }
}

void SlideshowScreen::renderSlide(Canvas& c)
{
    if (_showStatus) {
        renderStatus(c);
    } else if (_slide == kHome) {
        SmartHomeScreen::draw(c, -1);
    } else if (_slide == kWeather) {
        WeatherScreen::draw(c);
    } else if (_slide == kFocus) {
        _focus.render(c);
    } else {
        os().face.draw(c, 160, 82, 1.0f, kBackground);
    }
}

void SlideshowScreen::renderStatus(Canvas& c)
{
    // A running focus session or timer takes the place of the uptime.
    const FocusTimers& timers = os().timers;
    const bool session = timers.session().state() == ClockState::Running;
    const char* title = "UPTIME";
    char value[24];
    if (session || timers.timer().state() == ClockState::Running) {
        const uint32_t left = (session ? timers.session() : timers.timer()).shownSeconds();
        title = !session ? "TIMER" : timers.phase() == FocusPhase::Focus ? "FOCUS" : "BREAK";
        snprintf(value, sizeof(value), "%u:%02u", static_cast<unsigned>(left / 60),
                 static_cast<unsigned>(left % 60));
    } else {
        const uint32_t seconds = millis() / 1000;
        snprintf(value, sizeof(value), "%02u:%02u:%02u", static_cast<unsigned>(seconds / 3600),
                 static_cast<unsigned>(seconds / 60 % 60), static_cast<unsigned>(seconds % 60));
    }
    ui::text(c, title, 160, 14, ui::Font::Small, kTextMuted, ui::Align::Centre);
    ui::text(c, value, 160, 48, ui::Font::Huge, kOrange, ui::Align::Centre);

    const NetworkStatus status = os().network.status();
    const PowerManager& power = os().power;
    const bool fresh = static_cast<int32_t>(status.serverCheckedAt - _statusSince) >= 0;
    const Check checks[] = {checkWifi(status), checkServer(status, fresh), checkUsb(power),
                            checkBattery(power)};

    // The first thing to fix, or that there is none
    const bool lowBattery = checks[3].state == Check::Bad;
    const bool waiting = status.problem == AssistantError::Connecting ||
                         (status.problem == AssistantError::None && !(status.serverChecked && fresh));
    const bool wrong = !waiting && (status.problem != AssistantError::None || lowBattery);
    ui::text(c,
             waiting                                 ? "CHECKING..."
             : status.problem != AssistantError::None ? assistantErrorText(status.problem)
             : lowBattery                            ? "BATTERY IS LOW"
                                                     : "ALL GOOD",
             160, 74, ui::Font::Body, wrong ? kRed : waiting ? kTextDim : kOrange,
             ui::Align::Centre, 312);

    constexpr int kBoxWidth = 74;
    constexpr int kTop = 84;
    for (int i = 0; i < 4; ++i) {
        const Check& check = checks[i];
        const int x = 5 + i * 79;
        const int cx = x + kBoxWidth / 2;
        const uint16_t colour = check.state == Check::Good ? kOrange
                                : check.state == Check::Bad ? kRed
                                                            : kTextMuted;
        ui::box(c, x, kTop, kBoxWidth, 76, kPanel, check.state == Check::Bad ? kRed : kBorder);
        checkIcon(c, i, cx, kTop + 22, colour);
        static const char* const kNames[] = {"WI-FI", "SERVER", "USB", "BATTERY"};
        ui::text(c, kNames[i], cx, kTop + 51, ui::Font::Small, kTextDim, ui::Align::Centre);
        ui::text(c, check.text, cx, kTop + 67, ui::Font::Small,
                 check.state == Check::Bad ? kRed : kText, ui::Align::Centre, kBoxWidth - 4);
    }
}
