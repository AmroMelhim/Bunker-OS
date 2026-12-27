#include "screens/HomeScreen.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "screens/LauncherScreen.h"
#include "ui/Ui.h"

using namespace theme;

bool HomeScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::ConfirmPressed:
            os().sound(Tone::Select);
            os().screens.push(std::unique_ptr<Screen>(new LauncherScreen()));
            return true;
        case InputEvent::EncoderLeft:
            os().screens.showVolume(-1);
            return true;
        case InputEvent::EncoderRight:
            os().screens.showVolume(1);
            return true;
        case InputEvent::ActionPressed:
            os().sound(Tone::Select);
            _showStatus = !_showStatus;
            return true;
        case InputEvent::BackPressed: {
            // There is nothing to go back to, so the robot reacts to being poked.
            const uint32_t now = millis();
            _pokes = now - _pokedAt < 2500 ? _pokes + 1 : 1;
            _pokedAt = now;
            os().face.react(_pokes >= 3 ? Expression::Annoyed : Expression::Surprised,
                            _pokes >= 3 ? 2500 : 1200);
            os().sound(_pokes >= 3 ? Tone::Error : Tone::Adjust);
            return true;
        }
        default:
            return false;
    }
}

void HomeScreen::render(Canvas& c)
{
    if (_showStatus) {
        ui::statusBar(c, "STATUS");
        renderStatus(c);
        ui::footer(c, nullptr, "APPS", "FACE");
    } else {
        // Only the face, by design: the controls work here without being labelled.
        os().face.draw(c, 160, 74, 1.0f, kBackground);
    }
}

void HomeScreen::renderStatus(Canvas& c)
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
    ui::text(c, title, 160, 48, ui::Font::Small, kTextMuted, ui::Align::Centre);
    ui::text(c, value, 160, 86, ui::Font::Huge, kOrange, ui::Align::Centre);
    c.drawFastHLine(20, 100, 280, kBorder);
    ui::text(c, "SERVER", 20, 118, ui::Font::Small, kTextMuted);
    ui::text(c, networkStateText(os().network.status()), 20, 136, ui::Font::Body, kText);
    ui::text(c, "POWER", 300, 118, ui::Font::Small, kTextMuted, ui::Align::Right);
    ui::text(c, os().power.usbPresent() ? "USB" : "BATTERY", 300, 136, ui::Font::Body, kText,
             ui::Align::Right);
}
