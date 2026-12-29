#include "screens/WeatherScreen.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "face/Moods.h"
#include "screens/DeviceNotice.h"

using namespace theme;

namespace {

// The number with a degree sign, which the fonts don't have. x is the right edge.
void drawDegrees(Canvas& c, int value, int x, int y, ui::Font font, uint16_t colour)
{
    const bool large = font == ui::Font::Huge;
    const int r = large ? 5 : 2;
    char text[8];
    snprintf(text, sizeof(text), "%d", value);
    ui::text(c, text, x - 2 * r - 2, y, font, colour, ui::Align::Right);
    const int cy = y - (large ? 26 : 9);
    c.fillCircle(x - r, cy, r, colour);
    c.fillCircle(x - r, cy, large ? 2 : 1, kBackground);
}

int degreesWidth(Canvas& c, int value)
{
    char text[8];
    snprintf(text, sizeof(text), "%d", value);
    return ui::textWidth(c, text, ui::Font::Body) + 6;
}

}  // namespace

Expression WeatherScreen::mood()
{
    const Weather* today = os().devices.weather();
    return today == nullptr ? Expression::Count : moods::weather(*today);
}

void WeatherScreen::onEnter() { os().devices.watch(DeviceService::Watch::Weather); }

void WeatherScreen::onExit() { os().devices.watch(DeviceService::Watch::Nothing); }

bool WeatherScreen::onInput(InputEvent event)
{
    const bool turned = event == InputEvent::EncoderLeft || event == InputEvent::EncoderRight;
    if (!turned && event != InputEvent::ConfirmPressed) {
        return false;
    }
    if (os().devices.weather() != nullptr) {
        moods::nextWeather();
        os().sound(turned ? Tone::Move : Tone::Select);
    } else if (!turned) {
        retryDevices();
    }
    return true;
}

void WeatherScreen::draw(Canvas& c)
{
    const Weather* found = os().devices.weather();
    if (found == nullptr) {
        weatherNotice(c);
        return;
    }
    const Weather& today = *found;
    os().face.draw(c, 104, 68, 0.76f, kBackground);

    constexpr int kRight = 312;
    // Clears what the face throws around, such as rain
    c.fillRect(212, 0, kWidth - 212, 124, kBackground);
    drawDegrees(c, today.now, kRight, 46, ui::Font::Huge, kOrange);
    ui::text(c, today.name(), kRight, 70, ui::Font::Body, kText, ui::Align::Right, 100);
    // From the right, as the numbers differ in width
    const int lowAt = kRight - degreesWidth(c, today.low) - 14;
    const int highRight = lowAt - 8;
    const int highAt = highRight - degreesWidth(c, today.high) - 14;
    c.fillRect(highAt - 2, 82, kWidth - highAt + 2, 16, kBackground);
    c.fillTriangle(highAt, 93, highAt + 10, 93, highAt + 5, 85, kAmber);
    drawDegrees(c, today.high, highRight, 94, ui::Font::Body, kText);
    c.fillTriangle(lowAt, 86, lowAt + 10, 86, lowAt + 5, 94, kTextMuted);
    drawDegrees(c, today.low, kRight, 94, ui::Font::Body, kTextDim);
    const int age = static_cast<int>(today.age(DeviceService::clock()));
    if (age >= config::kWeatherOldSeconds) {
        char text[20];
        if (age < 3600) {
            snprintf(text, sizeof(text), "%d MIN AGO", age / 60);
        } else {
            snprintf(text, sizeof(text), "%d H AGO", age / 3600);
        }
        ui::text(c, text, kRight, 115, ui::Font::Small, kTextMuted, ui::Align::Right);
    }

    static const char* const kPartNames[Weather::kParts] = {"MORNING", "NOON", "EVENING", "NIGHT"};
    for (int i = 0; i < Weather::kParts; ++i) {
        const int x = 4 + i * 79;
        ui::box(c, x, 126, 75, 42, kPanel, kPanel);
        ui::text(c, kPartNames[i], x + 37, 142, ui::Font::Small, kTextDim, ui::Align::Centre);
        char value[8];
        snprintf(value, sizeof(value), "%d", today.parts[i]);
        const int width = ui::textWidth(c, value, ui::Font::Body);
        ui::text(c, value, x + 37 - width / 2 - 2, 161, ui::Font::Body, kText);
        c.fillCircle(x + 37 + (width + 1) / 2 + 2, 152, 2, kText);
        c.fillCircle(x + 37 + (width + 1) / 2 + 2, 152, 1, kPanel);
    }
}
