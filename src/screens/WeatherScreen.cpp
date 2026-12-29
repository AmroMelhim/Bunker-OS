#include "screens/WeatherScreen.h"

#include "core/System.h"
#include "face/Moods.h"
#include "services/Weather.h"

using namespace theme;

namespace {

int chosen = 0;  // Test weather. Kept while the screen is closed

const Weather& weather() { return kTestWeathers[chosen]; }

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

}  // namespace

Expression WeatherScreen::mood() { return moods::weather(weather()); }

bool WeatherScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            chosen = (chosen + (event == InputEvent::EncoderRight ? 1 : kTestWeatherCount - 1)) %
                     kTestWeatherCount;
            os().sound(Tone::Move);
            return true;
        case InputEvent::ConfirmPressed:
            moods::nextWeather();
            os().sound(Tone::Select);
            return true;
        default:
            return false;
    }
}

void WeatherScreen::draw(Canvas& c)
{
    const Weather& today = weather();
    os().face.draw(c, 104, 68, 0.76f, kBackground);

    constexpr int kRight = 312;
    // Clears what the face throws around, such as rain
    c.fillRect(212, 0, kWidth - 212, 124, kBackground);
    drawDegrees(c, today.now, kRight, 46, ui::Font::Huge, kOrange);
    ui::text(c, today.name, kRight, 70, ui::Font::Body, kText, ui::Align::Right, 100);
    c.fillTriangle(222, 93, 232, 93, 227, 85, kAmber);
    drawDegrees(c, today.high(), 263, 94, ui::Font::Body, kText);
    c.fillTriangle(272, 86, 282, 86, 277, 94, kTextMuted);
    drawDegrees(c, today.low(), kRight, 94, ui::Font::Body, kTextDim);
    ui::text(c, "TEST DATA", kRight, 115, ui::Font::Small, kTextMuted, ui::Align::Right);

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
