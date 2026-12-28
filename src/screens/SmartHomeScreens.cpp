#include "screens/SmartHomeScreens.h"

#include "core/System.h"
#include "screens/DeviceNotice.h"

using namespace theme;

namespace {

using Kind = DeviceCommand::Kind;

const char* const kLevelNames[] = {"LOW", "MEDIUM", "HIGH", "NOT KNOWN"};
const char* const kWarmthNames[] = {"COLD SKY", "WARM WHITE", "CANDLELIGHT", "NOT KNOWN"};

const HomeState& home() { return os().devices.home(); }
bool ready() { return os().devices.homeKnown() && os().network.status().wifi; }

// "fan_only" becomes "FAN ONLY"
struct Name {
    char text[NameList::kNameSize];
    explicit Name(const char* id)
    {
        size_t i = 0;
        for (; id[i] != '\0' && i < sizeof(text) - 1; ++i) {
            text[i] = id[i] == '_' ? ' ' : toupper(id[i]);
        }
        text[i] = '\0';
    }
};

void formatDegrees(char* out, size_t size, float value)
{
    if (isnan(value)) {
        snprintf(out, size, "--");
    } else {
        snprintf(out, size, "%.1f", value);
    }
}

// "OFF IN 25 MIN" or "ON IN 1H 05M"
void formatTimer(char* out, size_t size, const char* action, int minutes)
{
    if (minutes < 60) {
        snprintf(out, size, "%s IN %d MIN", action, minutes);
    } else {
        snprintf(out, size, "%s IN %dH %02dM", action, minutes / 60, minutes % 60);
    }
}

bool turned(InputEvent event)
{
    return event == InputEvent::EncoderLeft || event == InputEvent::EncoderRight;
}

int stepOf(InputEvent event) { return event == InputEvent::EncoderRight ? 1 : -1; }

// The next shown entry in a direction, or the same one at the end.
int nextShown(int from, int step, int count, bool (*shown)(int))
{
    for (int i = from + step; i >= 0 && i < count; i += step) {
        if (shown(i)) {
            return i;
        }
    }
    return from;
}

// Keeps the selection on something that is shown.
void settle(int& selected, int count, bool (*shown)(int))
{
    if (!shown(selected)) {
        const int up = nextShown(selected, -1, count, shown);
        selected = up != selected ? up : nextShown(selected, 1, count, shown);
    }
}

}  // namespace

// ---- Lights ----

void SmartHomeScreen::onEnter() { os().devices.watch(DeviceService::Watch::Home); }

void SmartHomeScreen::onExit() { os().devices.watch(DeviceService::Watch::Nothing); }

bool SmartHomeScreen::shown(int row)
{
    return row == kLamp ? home().hasLamp : row == kAc ? home().hasAc : home().hasBulb;
}

void SmartHomeScreen::move(int step)
{
    if (_editing) {
        const int next = constrain(_choice + step, 0, kLevelCount - 1);
        if (next != _choice) {
            _choice = next;
            os().sound(Tone::Move);
        }
        return;
    }
    const int next = nextShown(_row, step, kRowCount, shown);
    if (next != _row) {
        _row = next;
        os().sound(Tone::Move);
    }
}

void SmartHomeScreen::press()
{
    DeviceCommand command;
    switch (_row) {
        case kLamp:
            command.kind = Kind::Lamp;
            command.on = !home().lampOn;
            sendToDevices(command);
            break;
        case kBulb:
            command.kind = Kind::Bulb;
            command.on = !home().bulbOn;
            sendToDevices(command);
            break;
        case kBrightness:
        case kWarmth: {
            if (_editing) {
                command.kind = _row == kBrightness ? Kind::Brightness : Kind::Warmth;
                command.level = static_cast<Level>(_choice);
                _editing = false;
                sendToDevices(command);
                break;
            }
            const Level level = _row == kBrightness ? home().brightness : home().warmth;
            _choice = static_cast<int>(level == Level::Unknown ? Level::Medium : level);
            _editing = true;
            os().sound(Tone::Select);
            break;
        }
        case kAc:
            os().sound(Tone::Select);
            os().screens.push(std::unique_ptr<Screen>(new AcScreen()));
            break;
        default:
            break;
    }
}

bool SmartHomeScreen::onInput(InputEvent event)
{
    if (!ready()) {
        _editing = false;
        if (event == InputEvent::ActionPressed) {
            retryDevices();
            return true;
        }
        return false;
    }
    settle(_row, kRowCount, shown);
    if (!shown(_row)) {
        return false;
    }
    if (turned(event)) {
        move(stepOf(event));
        return true;
    }
    if (event == InputEvent::ConfirmPressed) {
        press();
        return true;
    }
    if (event == InputEvent::BackPressed && _editing) {
        _editing = false;
        os().sound(Tone::Back);
        return true;
    }
    return false;
}

void SmartHomeScreen::render(Canvas& c)
{
    if (deviceNotice(c, "HOME", os().devices.homeKnown(), false)) {
        _editing = false;
        return;
    }
    ui::statusBar(c, "HOME");
    const HomeState& state = home();
    if (!state.hasLamp && !state.hasBulb && !state.hasAc) {
        ui::notice(c, "NO DEVICES", "None are set up on the server.");
        ui::footer(c, "BACK", nullptr, nullptr);
        return;
    }
    const int before = _row;
    settle(_row, kRowCount, shown);
    _editing = _editing && _row == before;
    int place = 0;
    for (int row = 0; row < kRowCount; ++row) {
        if (!shown(row)) {
            continue;
        }
        const bool selected = row == _row;
        const bool editing = selected && _editing;
        char value[40] = "";
        uint16_t colour = kOrange;
        if (row == kBrightness || row == kWarmth) {
            const Level level = row == kBrightness ? state.brightness : state.warmth;
            const char* const* names = row == kBrightness ? kLevelNames : kWarmthNames;
            snprintf(value, sizeof(value), editing ? "< %s >" : "%s",
                     names[editing ? _choice : static_cast<int>(level)]);
            colour = level == Level::Unknown && !editing ? kTextMuted : kOrange;
        } else if (row == kAc) {
            char degrees[12];
            formatDegrees(degrees, sizeof(degrees), state.ac.temperature);
            const bool plain = state.ac.off() || isnan(state.ac.temperature);
            snprintf(value, sizeof(value), "%s%s%s", Name(state.ac.mode).text, plain ? "" : " ",
                     plain ? "" : degrees);
        }
        static const char* const kLabels[kRowCount] = {"LAMP", "BULB", "BRIGHTNESS", "WARMTH",
                                                       "AC"};
        ui::listRow(c, place, selected, kLabels[row], value, colour);
        if (row == kLamp || row == kBulb) {
            ui::toggle(c, 266, ui::rowTop(place) + 5, row == kLamp ? state.lampOn : state.bulbOn);
        }
        ++place;
    }
    ui::footer(c, _editing ? "UNDO" : "BACK",
               _editing                                  ? "TURN, PRESS TO SEND"
               : _row == kLamp                           ? (state.lampOn ? "TURN OFF" : "TURN ON")
               : _row == kBulb                           ? (state.bulbOn ? "TURN OFF" : "TURN ON")
               : _row == kAc                             ? "OPEN"
                                                         : "CHANGE",
               nullptr);
}

// ---- AC ----

void AcScreen::onEnter() { settle(_item, kItemCount, shown); }

bool AcScreen::shown(int item)
{
    const AcState& ac = home().ac;
    switch (item) {
        case kTemperature: return !isnan(ac.lowest) && !isnan(ac.highest);
        case kMode: return ac.modes.count > 0;
        case kFan: return ac.fans.count > 0;
        default: return true;
    }
}

void AcScreen::move(int step)
{
    const AcState& ac = home().ac;
    if (!_holding) {
        const int next = nextShown(_item, step, kItemCount, shown);
        if (next != _item) {
            _item = next;
            os().sound(Tone::Move);
        }
        return;
    }
    if (_item == kTemperature) {
        const float next = ac.stepped(_temperature, step > 0);
        if (next != _temperature) {
            _temperature = next;
            os().sound(Tone::Move);
        }
        return;
    }
    const NameList& names = _item == kMode ? ac.modes : ac.fans;
    _choice = (_choice + step + names.count) % names.count;
    os().sound(Tone::Move);
}

void AcScreen::press()
{
    const AcState& ac = home().ac;
    if (_item == kTimer) {
        os().sound(Tone::Select);
        os().screens.push(std::unique_ptr<Screen>(new AcTimerScreen()));
        return;
    }
    const NameList& names = _item == kMode ? ac.modes : ac.fans;
    const char* current = _item == kMode ? ac.mode : ac.fan;
    if (!_holding) {
        if (_item == kTemperature && !ac.adjustable()) {
            os().screens.toast("NOT IN THIS MODE");
            os().sound(Tone::Error);
            return;
        }
        _temperature = ac.temperature;
        _choice = max(names.find(current), 0);
        _holding = true;
        os().sound(Tone::Select);
        return;
    }
    _holding = false;
    DeviceCommand command;
    if (_item == kTemperature) {
        command.kind = Kind::Temperature;
        command.temperature = _temperature;
        if (fabsf(_temperature - ac.temperature) < 0.01f) {
            os().sound(Tone::Back);  // Nothing changed, so there is nothing to send
            return;
        }
    } else {
        command.kind = _item == kMode ? Kind::Mode : Kind::Fan;
        snprintf(command.name, sizeof(command.name), "%s", names.names[_choice]);
        if (strcmp(command.name, current) == 0) {
            os().sound(Tone::Back);
            return;
        }
    }
    sendToDevices(command);
}

void AcScreen::cancelTimers()
{
    const uint32_t now = DeviceService::clock();
    if (home().ac.onTimer.minutesLeft(now) > 0 || home().ac.offTimer.minutesLeft(now) > 0) {
        DeviceCommand command;
        command.kind = Kind::TimerCancel;
        sendToDevices(command);
    }
}

bool AcScreen::onInput(InputEvent event)
{
    if (!ready() || !home().hasAc) {
        _holding = false;
        if (event == InputEvent::ActionPressed) {
            retryDevices();
            return true;
        }
        return false;
    }
    if (turned(event)) {
        move(stepOf(event));
        return true;
    }
    switch (event) {
        case InputEvent::ConfirmPressed:
            press();
            return true;
        case InputEvent::ActionPressed:
            if (!_holding) {
                cancelTimers();
            }
            return true;
        case InputEvent::BackPressed:
            if (_holding) {
                _holding = false;
                os().sound(Tone::Back);
                return true;
            }
            return false;
        default:
            return false;
    }
}

void AcScreen::render(Canvas& c)
{
    if (deviceNotice(c, "AC", os().devices.homeKnown(), false)) {
        _holding = false;
        return;
    }
    ui::statusBar(c, "AC");
    const AcState& ac = home().ac;
    if (!home().hasAc || (ac.modes.count == 0 && isnan(ac.lowest))) {
        _holding = false;
        ui::notice(c, "AC NOT READY", "Home Assistant doesn't get an answer from it.");
        ui::footer(c, "BACK", nullptr, nullptr);
        return;
    }
    const int before = _item;
    settle(_item, kItemCount, shown);
    _holding = _holding && _item == before;

    // The slider. Grey while the AC is off, though it can still be set.
    constexpr int kX = 78;
    constexpr int kY = 86;
    constexpr int kRadius = 57;
    const bool holdingTemperature = _holding && _item == kTemperature;
    const float target = holdingTemperature ? _temperature : ac.temperature;
    char value[24];
    if (shown(kTemperature)) {
        const float range = ac.highest - ac.lowest;
        const bool known = !isnan(target) && range > 0.0f;
        const int steps = ac.step > 0.0f && range > 0.0f ? lroundf(range / ac.step) + 1 : 2;
        const bool selected = _item == kTemperature;
        ui::dial(c, kX, kY, kRadius, 8, known ? (target - ac.lowest) / range : 0.0f, steps,
                 !known ? kPanelAlt : ac.off() && !_holding ? kTextMuted : kOrange,
                 holdingTemperature ? kOrange : !known ? kPanelAlt : selected ? kText : kTextDim);
    }
    formatDegrees(value, sizeof(value), target);
    ui::text(c, value, kX, kY + 4, ui::Font::Title, holdingTemperature ? kOrange : kText,
             ui::Align::Centre);
    if (_item == kTemperature) {
        const int width = ui::textWidth(c, value, ui::Font::Title);
        c.fillRect(kX - width / 2, kY + 9, width, 2, kOrange);
    }
    char degrees[12];
    formatDegrees(degrees, sizeof(degrees), ac.room);
    snprintf(value, sizeof(value), "Room %s", degrees);
    ui::text(c, value, kX, kY + 28, ui::Font::Small, kTextDim, ui::Align::Centre);

    constexpr int kLeft = 152;
    constexpr int kWidth = 164;
    auto entry = [&](int item, int top, const char* label, const char* text, uint16_t colour) {
        if (item == _item) {
            ui::panel(c, kLeft, top, kWidth, 37, true);
        }
        ui::text(c, label, kLeft + 7, top + 15, ui::Font::Small,
                 item == _item ? kTextDim : kTextMuted);
        ui::text(c, text, kLeft + 7, top + 31, ui::Font::Body, colour, ui::Align::Left,
                 kWidth - 10);
    };
    auto choice = [&](int item, int top, const char* label, const NameList& names,
                      const char* current) {
        if (!shown(item)) {
            return;
        }
        const bool editing = _holding && item == _item;
        if (editing && _choice >= names.count) {
            _choice = 0;
        }
        char text[32];
        snprintf(text, sizeof(text), editing ? "< %s >" : "%s",
                 Name(editing ? names.names[_choice] : current).text);
        entry(item, top, label, text, editing ? kOrange : kText);
    };
    choice(kMode, 26, "MODE", ac.modes, ac.mode);
    choice(kFan, 66, "FAN", ac.fans, ac.fan);

    const uint32_t now = DeviceService::clock();
    const int on = ac.onTimer.minutesLeft(now);
    const int off = ac.offTimer.minutesLeft(now);
    char label[24] = "TIMER";
    snprintf(value, sizeof(value), "NONE");
    if (on > 0 && off > 0) {
        formatTimer(label, sizeof(label), "ON", on);
        formatTimer(value, sizeof(value), "OFF", off);
    } else if (on > 0 || off > 0) {
        formatTimer(value, sizeof(value), on > 0 ? "ON" : "OFF", on > 0 ? on : off);
    }
    entry(kTimer, 106, label, value, on > 0 || off > 0 ? kOrange : kTextDim);

    ui::footer(c, _holding ? "UNDO" : "BACK",
               _holding                             ? "TURN, PRESS TO SEND"
               : _item == kTimer                    ? "SET"
                                                    : "CHANGE",
               !_holding && (on > 0 || off > 0) ? "CANCEL TIMER" : nullptr);
}

// ---- AC timer ----

void AcTimerScreen::onEnter() { _switchOn = home().ac.off(); }

bool AcTimerScreen::onInput(InputEvent event)
{
    constexpr int kMost = 24 * 60;
    if (turned(event)) {
        const bool up = event == InputEvent::EncoderRight;
        const int at = up ? _minutes : _minutes - 1;
        const int step = at < 60 ? 5 : at < 180 ? 15 : at < 720 ? 30 : 60;
        const int next = constrain(_minutes + (up ? step : -step), 5, kMost);
        if (next != _minutes) {
            _minutes = next;
            os().sound(Tone::Move);
        }
        return true;
    }
    if (event == InputEvent::ActionPressed) {
        _switchOn = !_switchOn;
        os().sound(Tone::Select);
        return true;
    }
    if (event == InputEvent::ConfirmPressed) {
        if (!ready()) {
            os().screens.toast("SERVER NOT REACHABLE");
            os().sound(Tone::Error);
            return true;
        }
        DeviceCommand command;
        command.kind = _switchOn ? Kind::TimerOn : Kind::TimerOff;
        command.minutes = _minutes;
        sendToDevices(command);
        os().screens.pop();
        return true;
    }
    return false;
}

void AcTimerScreen::render(Canvas& c)
{
    constexpr int kCentre = 221;
    ui::statusBar(c, "AC TIMER");
    ui::ring(c, 64, 85, 56, 8, 0.0f, min(_minutes, 60) / 60.0f, kOrange);
    os().face.draw(c, 64, 78, 0.42f, kBackground);
    ui::text(c, _switchOn ? "TURN ON IN" : "TURN OFF IN", kCentre, 46, ui::Font::Body, kOrange,
             ui::Align::Centre);
    char value[24];
    snprintf(value, sizeof(value), "%d:%02d", _minutes / 60, _minutes % 60);
    ui::text(c, value, kCentre, 105, ui::Font::Clock, kText, ui::Align::Centre);
    ui::text(c, "hours : minutes", kCentre, 122, ui::Font::Small, kTextMuted, ui::Align::Centre);
    const AcState& ac = home().ac;
    if ((_switchOn ? ac.onTimer : ac.offTimer).minutesLeft(DeviceService::clock()) > 0) {
        ui::text(c, _switchOn ? "Replaces the running on timer" : "Replaces the running off timer",
                 kCentre, 140, ui::Font::Small, kTextDim, ui::Align::Centre);
    }
    ui::footer(c, "BACK", "START", _switchOn ? "SET TO OFF" : "SET TO ON");
}
