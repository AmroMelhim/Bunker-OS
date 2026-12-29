#include "screens/SettingsScreen.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "screens/ConfirmScreen.h"
#include "screens/DiagnosticsScreens.h"
#include "screens/NetworkScreen.h"

using namespace theme;

namespace {
enum Row { kVolume, kMute, kSounds, kBrightness, kMotion, kSleep, kNetwork, kDiagnostics,
           kSystemInfo, kRestart, kRowCount };
const char* const kLabels[kRowCount] = {"SPEAKER VOLUME", "MUTE",       "UI SOUNDS",
                                        "BRIGHTNESS",     "IDLE MOTION", "SLEEP AFTER",
                                        "NETWORK",        "DIAGNOSTICS", "SYSTEM INFO",
                                        "RESTART"};
const uint8_t kSleepChoices[] = {0, 1, 2, 5, 10};

uint8_t nextSleepChoice(uint8_t current)
{
    for (uint8_t choice : kSleepChoices) {
        if (choice > current) {
            return choice;
        }
    }
    return kSleepChoices[0];
}
}  // namespace

bool SettingsScreen::onInput(InputEvent event)
{
    if (_editing) {
        Settings values = os().settings.get();
        switch (event) {
            case InputEvent::EncoderLeft:
            case InputEvent::EncoderRight: {
                const int step = event == InputEvent::EncoderRight ? config::kBrightnessStep
                                                                   : -config::kBrightnessStep;
                values.brightness = constrain(values.brightness + step, config::kMinBrightness, 100);
                os().applySettings(values);
                os().sound(Tone::Move);
                return true;
            }
            case InputEvent::ConfirmPressed:
                os().sound(Tone::Select);
                _editing = false;
                return true;
            case InputEvent::BackPressed:
                os().sound(Tone::Back);
                _editing = false;
                return true;
            default:
                return false;
        }
    }
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            if (_list.move(event == InputEvent::EncoderRight ? 1 : -1, kRowCount)) {
                os().sound(Tone::Move);
            }
            return true;
        case InputEvent::ConfirmPressed:
            activate();
            return true;
        default:
            return false;
    }
}

void SettingsScreen::activate()
{
    Settings values = os().settings.get();
    ScreenManager& screens = os().screens;
    switch (_list.selected()) {
        case kVolume:
            screens.showVolume();
            break;
        case kMute:
            values.muted = !values.muted;
            os().applySettings(values);
            break;
        case kSounds:
            values.uiSounds = !values.uiSounds;
            os().applySettings(values);
            break;
        case kBrightness:
            _editing = true;
            break;
        case kMotion:
            values.idleMotion = !values.idleMotion;
            os().applySettings(values);
            break;
        case kSleep:
            values.sleepMinutes = nextSleepChoice(values.sleepMinutes);
            os().applySettings(values);
            break;
        case kNetwork:
            screens.push(std::unique_ptr<Screen>(new NetworkScreen()));
            break;
        case kDiagnostics:
            screens.push(std::unique_ptr<Screen>(new DiagnosticsScreen()));
            break;
        case kSystemInfo:
            screens.push(std::unique_ptr<Screen>(new SystemInfoScreen()));
            break;
        case kRestart:
            screens.push(std::unique_ptr<Screen>(
                new ConfirmScreen("RESTART 3-BD?", "Settings are kept.", [] { os().restart(); })));
            break;
    }
    os().sound(Tone::Select);  // After the change, so it is heard when sounds are switched on
}

void SettingsScreen::render(Canvas& c)
{
    const Settings& values = os().settings.get();
    ui::statusBar(c, "SETTINGS");
    const int first = _list.firstVisible(ui::kBarList.rows);
    for (int i = 0; i < ui::kBarList.rows && first + i < kRowCount; ++i) {
        const int row = first + i;
        const bool selected = row == _list.selected();
        char value[12] = "";
        if (row == kBrightness) {
            snprintf(value, sizeof(value), _editing ? "< %d%% >" : "%d%%", values.brightness);
        } else if (row == kSleep) {
            snprintf(value, sizeof(value), values.sleepMinutes == 0 ? "NEVER" : "%d MIN",
                     values.sleepMinutes);
        } else if (row == kNetwork || row == kDiagnostics || row == kSystemInfo) {
            snprintf(value, sizeof(value), ">");
        }
        ui::listRow(c, ui::kBarList, i, selected, kLabels[row], value);
        if (row == kVolume) {
            c.fillRect(196, ui::kBarList.rowTop(i) + 6, 108, 15, kBackground);
            ui::volumeBar(c, 200, ui::kBarList.rowTop(i) + 9, 102, 9);
        }
        if (row == kMute || row == kSounds || row == kMotion) {
            ui::toggle(c, 266, ui::kBarList.rowTop(i) + 6,
                       row == kMute     ? values.muted
                       : row == kSounds ? values.uiSounds
                                        : values.idleMotion,
                       selected);
        }
    }
    ui::scrollBar(c, ui::kBarList, first, kRowCount);
}
