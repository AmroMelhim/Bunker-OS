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

// "OFF IN 25M" or "ON IN 1H05"
void formatTimer(char* out, size_t size, const char* action, int minutes)
{
    if (minutes < 60) {
        snprintf(out, size, "%s IN %dM", action, minutes);
    } else {
        snprintf(out, size, "%s IN %dH%02d", action, minutes / 60, minutes % 60);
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

// ---- Boxes ----

namespace {

void lampIcon(Canvas& c, int cx, int cy, bool on, uint16_t colour)
{
    c.fillTriangle(cx - 11, cy - 24, cx + 11, cy - 24, cx - 21, cy, colour);
    c.fillTriangle(cx + 11, cy - 24, cx - 21, cy, cx + 21, cy, colour);
    c.fillRect(cx - 2, cy, 4, 21, colour);
    c.fillRect(cx - 12, cy + 20, 24, 4, colour);
    if (on) {
        const int reach = 3 + millis() / 300 % 3 * 2;
        for (int side = -1; side <= 1; side += 2) {
            c.fillRect(cx + side * 13 - 1, cy + 5, 3, reach, colour);
        }
    }
}

void bulbIcon(Canvas& c, int cx, int cy, bool on, uint16_t colour, uint16_t background)
{
    c.fillCircle(cx, cy - 6, 14, colour);
    c.fillRect(cx - 7, cy + 5, 15, 8, colour);
    c.fillRect(cx - 7, cy + 10, 15, 2, background);
    c.fillRect(cx - 5, cy + 14, 11, 3, colour);
    if (on) {
        // The rays take turns
        const int bright = millis() / 180 % 5;
        for (int i = 0; i < 5; ++i) {
            const float angle = (180 + i * 45) * static_cast<float>(M_PI) / 180.0f;
            const float from = 19.0f;
            const float to = i == bright ? 29.0f : 25.0f;
            for (int thick = 0; thick < 2; ++thick) {
                c.drawLine(cx + lroundf(cosf(angle) * from) + thick,
                           cy - 6 + lroundf(sinf(angle) * from),
                           cx + lroundf(cosf(angle) * to) + thick,
                           cy - 6 + lroundf(sinf(angle) * to), colour);
            }
        }
    } else {
        c.fillRect(cx - 4, cy - 9, 2, 14, background);
        c.fillRect(cx + 3, cy - 9, 2, 14, background);
    }
}

void acIcon(Canvas& c, int cx, int cy, bool on, uint16_t colour, uint16_t background)
{
    c.fillRoundRect(cx - 27, cy - 22, 54, 23, 4, colour);
    c.fillRect(cx - 21, cy - 7, 42, 2, background);
    c.fillRect(cx + 15, cy - 17, 5, 3, background);
    if (on) {
        // Air that flows down
        const int phase = millis() / 90;
        for (int column = -1; column <= 1; ++column) {
            for (int i = 0; i < 4; ++i) {
                const int along = (phase + i * 5) % 20;
                c.fillRect(cx + column * 15 - 1 + lroundf(sinf(along * 0.55f) * 3.0f),
                           cy + 5 + along, 3, 3, colour);
            }
        }
    }
}

}  // namespace

void SmartHomeScreen::onEnter() { os().devices.watch(DeviceService::Watch::Home); }

void SmartHomeScreen::onExit() { os().devices.watch(DeviceService::Watch::Nothing); }

bool SmartHomeScreen::shown(int box)
{
    return box == kLamp ? home().hasLamp : box == kBulb ? home().hasBulb : home().hasAc;
}

void SmartHomeScreen::press()
{
    DeviceCommand command;
    if (_box == kAc) {
        const AcState& ac = home().ac;
        command.kind = Kind::Mode;
        const char* mode = "off";
        if (ac.off()) {
            // The way it was last on. Without a memory of that, cooling.
            const char* last = os().settings.get().acMode;
            mode = ac.modes.find(last) >= 0 ? last : "cool";
            for (int i = 0; i < ac.modes.count && ac.modes.find(mode) < 0; ++i) {
                mode = strcmp(ac.modes.names[i], "off") != 0 ? ac.modes.names[i] : mode;
            }
        }
        if (!ac.known() || ac.modes.find(mode) < 0) {
            os().screens.toast("AC NOT READY");
            os().sound(Tone::Error);
            return;
        }
        snprintf(command.name, sizeof(command.name), "%s", mode);
    } else {
        command.kind = _box == kLamp ? Kind::Lamp : Kind::Bulb;
        command.on = _box == kLamp ? !home().lampOn : !home().bulbOn;
    }
    sendToDevices(command);
}

void SmartHomeScreen::openOptions()
{
    if (_box == kLamp) {
        return;  // It can only be switched
    }
    os().sound(Tone::Select);
    os().screens.push(_box == kBulb ? std::unique_ptr<Screen>(new BulbScreen())
                                    : std::unique_ptr<Screen>(new AcScreen()));
}

bool SmartHomeScreen::onInput(InputEvent event)
{
    if (!ready()) {
        if (event == InputEvent::ActionPressed) {
            retryDevices();
            return true;
        }
        return false;
    }
    settle(_box, kBoxCount, shown);
    if (!shown(_box)) {
        return false;
    }
    if (turned(event)) {
        const int next = nextShown(_box, stepOf(event), kBoxCount, shown);
        if (next != _box) {
            _box = next;
            os().sound(Tone::Move);
        }
        return true;
    }
    if (event == InputEvent::ConfirmPressed) {
        press();
        return true;
    }
    if (event == InputEvent::ActionPressed) {
        openOptions();
        return true;
    }
    return false;
}

void SmartHomeScreen::render(Canvas& c)
{
    settle(_box, kBoxCount, shown);
    draw(c, _box);
}

void SmartHomeScreen::draw(Canvas& c, int selected)
{
    if (deviceNotice(c, os().devices.homeKnown(), false)) {
        return;
    }
    const HomeState& state = home();
    int count = 0;
    for (int box = 0; box < kBoxCount; ++box) {
        count += shown(box) ? 1 : 0;
    }
    if (count == 0) {
        ui::notice(c, "NO DEVICES", "None are set up on the server.");
        return;
    }
    os().face.draw(c, 160, 19, 0.3f, kBackground);

    constexpr int kBoxWidth = 94;
    constexpr int kStep = 104;
    constexpr int kTop = 48;
    int cx = 160 - (count - 1) * kStep / 2;
    for (int box = 0; box < kBoxCount; ++box) {
        if (!shown(box)) {
            continue;
        }
        const bool on = box == kLamp ? state.lampOn : box == kBulb ? state.bulbOn : state.ac.known() && !state.ac.off();
        const uint16_t fill = on ? kOrange : kPanel;
        const uint16_t ink = on ? kBackground : kTextDim;
        ui::box(c, cx - kBoxWidth / 2, kTop, kBoxWidth, 110, fill, on ? kOrange : kBorder);
        char value[24];
        snprintf(value, sizeof(value), on ? "ON" : "OFF");
        const char* name = "LAMP";
        if (box == kLamp) {
            lampIcon(c, cx, kTop + 37, on, ink);
        } else if (box == kBulb) {
            name = "BULB";
            bulbIcon(c, cx, kTop + 40, on, ink, fill);
        } else {
            name = "AC";
            acIcon(c, cx, kTop + 36, on, ink, fill);
            if (!state.ac.known()) {
                snprintf(value, sizeof(value), "NOT READY");
            } else if (on) {
                char degrees[12];
                formatDegrees(degrees, sizeof(degrees), state.ac.temperature);
                const bool plain = isnan(state.ac.temperature);
                snprintf(value, sizeof(value), "%s%s%s", Name(state.ac.mode).text, plain ? "" : " ",
                         plain ? "" : degrees);
            }
        }
        ui::text(c, name, cx, kTop + 84, ui::Font::Body, on ? kBackground : kText,
                 ui::Align::Centre);
        ui::text(c, value, cx, kTop + 101, ui::Font::Small, ink, ui::Align::Centre, kBoxWidth - 6);
        if (box == selected) {
            ui::brackets(c, cx - kBoxWidth / 2, kTop, kBoxWidth, 110);
        }
        cx += kStep;
    }
}

// ---- Bulb ----

bool BulbScreen::onInput(InputEvent event)
{
    if (!ready() || !home().hasBulb) {
        _holding = false;
        if (event == InputEvent::ActionPressed) {
            retryDevices();
            return true;
        }
        return false;
    }
    if (turned(event)) {
        int& value = _holding ? _choice : _item;
        const int next = constrain(value + stepOf(event), 0, (_holding ? kLevelCount : +kItemCount) - 1);
        if (next != value) {
            value = next;
            os().sound(Tone::Move);
        }
        return true;
    }
    if (event == InputEvent::ConfirmPressed) {
        if (_holding) {
            DeviceCommand command;
            command.kind = _item == kBrightness ? Kind::Brightness : Kind::Warmth;
            command.level = static_cast<Level>(_choice);
            _holding = false;
            sendToDevices(command);
        } else {
            const Level level = _item == kBrightness ? home().brightness : home().warmth;
            _choice = static_cast<int>(level == Level::Unknown ? Level::Medium : level);
            _holding = true;
            os().sound(Tone::Select);
        }
        return true;
    }
    if (event == InputEvent::BackPressed && _holding) {
        _holding = false;
        os().sound(Tone::Back);
        return true;
    }
    return false;
}

void BulbScreen::render(Canvas& c)
{
    if (deviceNotice(c, os().devices.homeKnown(), false)) {
        _holding = false;
        return;
    }
    const HomeState& state = home();
    const int levels[kItemCount] = {
        _holding && _item == kBrightness ? _choice : static_cast<int>(state.brightness),
        _holding && _item == kWarmth ? _choice : static_cast<int>(state.warmth)};

    // The bulb, lit the way it is set
    constexpr int kX = 76;
    constexpr int kY = 78;
    static const uint16_t kGlow[] = {kText, kAmber, kOrange, kOrange};
    const uint16_t glow = kGlow[levels[kWarmth]];
    c.fillCircle(kX, kY, 44, glow);
    c.fillCircle(kX, kY, 40, kBackground);
    ui::box(c, kX - 19, kY + 42, 39, 16, glow, glow);
    c.fillRect(kX - 15, kY + 48, 31, 2, kBackground);
    c.fillRect(kX - 12, kY + 61, 25, 5, glow);
    os().face.draw(c, kX, kY - 6, 0.35f, kBackground);
    if (state.bulbOn) {
        const float length = levels[kBrightness] == 0 ? 6.0f : levels[kBrightness] == 1 ? 11.0f : 17.0f;
        for (int i = 0; i < 9; ++i) {
            const float angle = (157.5f + i * 28.0f) * static_cast<float>(M_PI) / 180.0f;
            const float to = 52.0f + length + 2.0f * sinf(millis() * 0.006f + i * 1.4f);
            for (int thick = 0; thick < 3; ++thick) {
                c.drawLine(kX + lroundf(cosf(angle) * 52) + thick, kY + lroundf(sinf(angle) * 52),
                           kX + lroundf(cosf(angle) * to) + thick, kY + lroundf(sinf(angle) * to),
                           glow);
            }
        }
    }

    for (int item = 0; item < kItemCount; ++item) {
        const bool selected = item == _item;
        const bool editing = selected && _holding;
        const int top = 14 + item * 76;
        ui::box(c, 160, top, 150, 64, editing ? kOrange : kPanel, editing ? kOrange : kBorder);
        ui::text(c, item == kBrightness ? "BRIGHTNESS" : "WARMTH", 170, top + 18, ui::Font::Small,
                 editing ? kBackground : kTextDim);
        ui::text(c, (item == kBrightness ? kLevelNames : kWarmthNames)[levels[item]], 170, top + 38,
                 ui::Font::Body, editing ? kBackground : kText);
        for (int i = 0; i < kLevelCount; ++i) {
            const bool lit = levels[item] < kLevelCount &&
                             (item == kBrightness ? i <= levels[item] : i == levels[item]);
            c.fillRect(170 + i * 44, top + 48, 40, 7,
                       editing ? (lit ? kBackground : kTextMuted) : lit ? kOrange : kPanelAlt);
        }
        if (selected) {
            ui::brackets(c, 160, top, 150, 64);
        }
    }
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
    if (deviceNotice(c, os().devices.homeKnown(), false)) {
        _holding = false;
        return;
    }
    const AcState& ac = home().ac;
    if (!home().hasAc || (ac.modes.count == 0 && isnan(ac.lowest))) {
        _holding = false;
        ui::notice(c, "AC NOT READY", "Home Assistant doesn't get an answer from it.");
        return;
    }
    const int before = _item;
    settle(_item, kItemCount, shown);
    _holding = _holding && _item == before;

    // The slider. Grey while the AC is off, though it can still be set.
    constexpr int kX = 80;
    constexpr int kY = 90;
    constexpr int kRadius = 74;
    const bool holdingTemperature = _holding && _item == kTemperature;
    const float target = holdingTemperature ? _temperature : ac.temperature;
    char value[24];
    if (shown(kTemperature)) {
        const float range = ac.highest - ac.lowest;
        const bool known = !isnan(target) && range > 0.0f;
        const int steps = ac.step > 0.0f && range > 0.0f ? lroundf(range / ac.step) + 1 : 2;
        const bool selected = _item == kTemperature;
        ui::dial(c, kX, kY, kRadius, 11, known ? (target - ac.lowest) / range : 0.0f, steps,
                 !known ? kPanelAlt : ac.off() && !_holding ? kTextMuted : kOrange,
                 holdingTemperature ? kOrange : !known ? kPanelAlt : selected ? kText : kTextDim);
    }
    formatDegrees(value, sizeof(value), target);
    ui::text(c, value, kX, kY + 4, ui::Font::Title, holdingTemperature ? kOrange : kText,
             ui::Align::Centre);
    if (_item == kTemperature) {
        const int width = ui::textWidth(c, value, ui::Font::Title);
        c.fillRect(kX - width / 2, kY + 9, width, 3, kOrange);
    }
    char degrees[12];
    formatDegrees(degrees, sizeof(degrees), ac.room);
    snprintf(value, sizeof(value), "Room %s", degrees);
    ui::text(c, value, kX, kY + 28, ui::Font::Small, kTextDim, ui::Align::Centre);

    constexpr int kLeft = 164;
    constexpr int kWidth = 148;
    auto entry = [&](int item, int top, const char* label, const char* text, uint16_t colour) {
        if (item == _item) {
            const bool holding = _holding;
            ui::box(c, kLeft, top, kWidth, 44, holding ? kOrange : kPanel, holding ? kOrange : kPanel);
            ui::brackets(c, kLeft, top, kWidth, 44);
            colour = holding ? kBackground : colour;
        }
        ui::text(c, label, kLeft + 8, top + 17, ui::Font::Small,
                 item != _item ? kTextMuted : _holding ? kBackground : kTextDim);
        ui::text(c, text, kLeft + 8, top + 35, ui::Font::Body, colour, ui::Align::Left,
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
    choice(kMode, 8, "MODE", ac.modes, ac.mode);
    choice(kFan, 63, "FAN", ac.fans, ac.fan);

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
    entry(kTimer, 118, label, value, on > 0 || off > 0 ? kOrange : kTextDim);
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
    constexpr int kCentre = 228;
    ui::ring(c, 68, 85, 64, 9, 0.0f, min(_minutes, 60) / 60.0f, kOrange);
    os().face.draw(c, 68, 78, 0.46f, kBackground);
    ui::text(c, _switchOn ? "TURN ON IN" : "TURN OFF IN", kCentre, 38, ui::Font::Body, kOrange,
             ui::Align::Centre);
    char value[24];
    snprintf(value, sizeof(value), "%d:%02d", _minutes / 60, _minutes % 60);
    ui::text(c, value, kCentre, 104, ui::Font::Clock, kText, ui::Align::Centre);
    ui::text(c, "hours : minutes", kCentre, 126, ui::Font::Small, kTextMuted, ui::Align::Centre);
    const AcState& ac = home().ac;
    if ((_switchOn ? ac.onTimer : ac.offTimer).minutesLeft(DeviceService::clock()) > 0) {
        ui::text(c, _switchOn ? "Replaces the running on timer" : "Replaces the running off timer",
                 kCentre, 150, ui::Font::Small, kTextDim, ui::Align::Centre);
    }
}
