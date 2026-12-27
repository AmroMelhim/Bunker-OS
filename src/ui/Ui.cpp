#include "ui/Ui.h"

#include <math.h>
#include <string.h>

#include "config/AppConfig.h"
#include "core/System.h"

namespace ui {

using namespace theme;

namespace {

void selectFont(Canvas& c, Font font)
{
    switch (font) {
        case Font::Small: c.setTextFont(2); break;
        case Font::Body: c.setFreeFont(&FreeMonoBold9pt7b); break;
        case Font::Title: c.setFreeFont(&FreeMonoBold12pt7b); break;
        case Font::Huge: c.setFreeFont(&FreeMonoBold24pt7b); break;
        case Font::Clock: c.setTextFont(7); break;
    }
}

}  // namespace

int textWidth(Canvas& c, const char* value, Font font)
{
    selectFont(c, font);
    return c.textWidth(value);
}

void text(Canvas& c, const char* value, int x, int y, Font font, uint16_t colour, Align align,
          int maxWidth)
{
    selectFont(c, font);
    char shortened[48];
    if (maxWidth > 0 && c.textWidth(value) > maxWidth) {
        strncpy(shortened, value, sizeof(shortened) - 3);
        shortened[sizeof(shortened) - 3] = '\0';
        size_t length = strlen(shortened);
        do {
            strcpy(shortened + length, "..");
        } while (c.textWidth(shortened) > maxWidth && length-- > 1);
        value = shortened;
    }
    c.setTextColor(colour);
    c.setTextDatum(align == Align::Left     ? L_BASELINE
                   : align == Align::Centre ? C_BASELINE
                                            : R_BASELINE);
    c.drawString(value, x, y);
}

void wrappedText(Canvas& c, const char* value, int cx, int y, int width, int lineHeight,
                 int maxLines, Font font, uint16_t colour)
{
    char line[64];
    while (*value != '\0' && maxLines-- > 0) {
        size_t length = 0;  // Longest run of whole words that fits
        for (size_t end = 1; end < sizeof(line); ++end) {
            const char next = value[end];
            if (next != ' ' && next != '\0') {
                continue;
            }
            memcpy(line, value, end);
            line[end] = '\0';
            if (length > 0 && textWidth(c, line, font) > width) {
                break;
            }
            length = end;
            if (next == '\0') {
                break;
            }
        }
        if (length == 0) {
            length = min(strlen(value), sizeof(line) - 1);
        }
        memcpy(line, value, length);
        line[length] = '\0';
        text(c, line, cx, y, font, colour, Align::Centre, width);
        y += lineHeight;
        value += length;
        while (*value == ' ') {
            ++value;
        }
    }
}

void formatTime(char* out, size_t size, uint32_t samples)
{
    const uint32_t seconds = samples / config::kSampleRate;
    snprintf(out, size, "%u:%02u", static_cast<unsigned>(seconds / 60),
             static_cast<unsigned>(seconds % 60));
}

void battery(Canvas& c)
{
    const PowerManager& power = os().power;
    const int percent = power.batteryPercent();
    constexpr int kX = 284;
    constexpr int kY = 4;
    constexpr int kW = 28;
    constexpr int kH = 14;
    c.drawRect(kX, kY, kW, kH, kTextDim);
    c.fillRect(kX + kW, kY + 4, 3, kH - 8, kTextDim);
    c.fillRect(kX + 2, kY + 2, (kW - 4) * percent / 100, kH - 4,
               percent <= config::kLowBatteryPercent ? kRed : kTextDim);
    if (power.usbPresent()) {
        // A lightning bolt with a dark outline, so the fill stays readable around it
        auto bolt = [&c](int dx, int dy, uint16_t colour) {
            const int x = kX + kW / 2 + dx;
            const int y = kY + kH / 2 + dy;
            c.fillTriangle(x + 2, y - 7, x - 5, y + 1, x + 1, y + 1, colour);
            c.fillTriangle(x - 2, y + 6, x + 4, y - 2, x - 2, y - 2, colour);
        };
        for (int dx = -2; dx <= 2; ++dx) {
            bolt(dx, 0, kBackground);
        }
        bolt(0, 0, kOrange);
    }
}

void statusBar(Canvas& c, const char* title)
{
    os().face.drawMini(c, 18, 11, kBackground);
    text(c, title, 40, 16, Font::Body, kText, Align::Left, 235);
    battery(c);
}

int keyHint(Canvas& c, int x, int baseline, Key key, const char* label)
{
    if (key == Key::Knob) {
        c.fillCircle(x + 4, baseline - 5, 4, kOrange);
    } else {
        c.fillRect(x, baseline - 9, 9, 9, key == Key::Red ? kRed : kGreen);
    }
    text(c, label, x + 14, baseline, Font::Small, kTextDim);
    return x + 14 + textWidth(c, label, Font::Small);
}

void footer(Canvas& c, const char* red, const char* knob, const char* green)
{
    const int baseline = kContentBottom + 16;
    if (red != nullptr) {
        keyHint(c, 6, baseline, Key::Red, red);
    }
    if (knob != nullptr) {
        keyHint(c, (kWidth - 14 - textWidth(c, knob, Font::Small)) / 2, baseline, Key::Knob, knob);
    }
    if (green != nullptr) {
        c.fillRect(kWidth - 15, baseline - 9, 9, 9, kGreen);
        text(c, green, kWidth - 20, baseline, Font::Small, kTextDim, Align::Right);
    }
}

void panel(Canvas& c, int x, int y, int w, int h, bool selected)
{
    c.fillRect(x, y, w, h, selected ? kSelection : kPanel);
    c.drawRect(x, y, w, h, selected ? kOrange : kBorder);
    if (selected) {
        c.drawRect(x + 1, y + 1, w - 2, h - 2, kOrange);
    }
}

void segmentedBar(Canvas& c, int x, int y, int w, int h, int percent, int segments,
                  uint16_t colour)
{
    const int lit = (percent * segments + 99) / 100;
    for (int i = 0; i < segments; ++i) {
        const int left = x + w * i / segments;
        const int right = x + w * (i + 1) / segments - 2;
        c.fillRect(left, y, right - left, h, i < lit ? colour : kPanelAlt);
    }
}

void volumeBar(Canvas& c, int x, int y, int w, int h)
{
    const Settings& values = os().settings.get();
    segmentedBar(c, x, y, w, h, values.volume, config::kVolumeSegments,
                 values.muted ? kTextMuted : kOrange);
}

void ring(Canvas& c, int cx, int cy, int radius, int thickness, float from, float to,
          uint16_t colour)
{
    constexpr int kSegments = 60;
    constexpr float kTurn = 2.0f * static_cast<float>(M_PI);
    const int first = static_cast<int>(from * kSegments);
    const int last = static_cast<int>(ceilf(to * kSegments));
    const float middle = radius - thickness / 2.0f;
    for (int y = -radius - 1; y <= radius + 1; ++y) {
        for (int x = -radius - 1; x <= radius + 1; ++x) {
            const float distance = sqrtf(static_cast<float>(x * x + y * y));
            const float edge = thickness / 2.0f - fabsf(distance - middle);
            if (edge <= -0.5f) {
                continue;
            }
            // Clockwise from the top, in segments
            float at = atan2f(x, -y) / kTurn;
            at = (at < 0.0f ? at + 1.0f : at) * kSegments;
            const int segment = min(static_cast<int>(at), kSegments - 1);
            const float inside = at - segment;
            const float gap = min(inside, 1.0f - inside) * kTurn * distance / kSegments - 0.9f;
            const float alpha = min(1.0f, min(edge, gap) + 0.5f);
            if (alpha > 0.03f) {
                const uint16_t base = segment >= first && segment < last ? colour : kPanelAlt;
                c.drawPixel(cx + x, cy + y,
                            c.alphaBlend(static_cast<uint8_t>(alpha * 255.0f), base, kBackground));
            }
        }
    }
}

void toggle(Canvas& c, int x, int y, bool on)
{
    c.fillRect(x, y, 34, 15, on ? kOrange : kDeepBlack);
    c.drawRect(x, y, 34, 15, on ? kOrange : kTextMuted);
    c.fillRect(on ? x + 19 : x + 3, y + 3, 12, 9, on ? kDeepBlack : kTextMuted);
}

bool ListState::move(int step, int count)
{
    const int next = _selected + step;
    if (next < 0 || next >= count) {
        return false;
    }
    _selected = next;
    return true;
}

int ListState::firstVisible(int visibleRows)
{
    if (_selected < _first) {
        _first = _selected;
    } else if (_selected >= _first + visibleRows) {
        _first = _selected - visibleRows + 1;
    }
    return _first;
}

int rowTop(int visibleIndex) { return kContentTop + 1 + visibleIndex * kRowHeight; }

void listRow(Canvas& c, int visibleIndex, bool selected, const char* label, const char* value)
{
    const int y = rowTop(visibleIndex);
    if (selected) {
        panel(c, 4, y, 304, kRowHeight - 1, true);
    } else {
        c.drawFastHLine(8, y + kRowHeight - 1, 296, kPanelAlt);
    }
    text(c, label, 12, y + 17, Font::Body, selected ? kText : kTextDim, Align::Left, 190);
    if (value != nullptr) {
        text(c, value, 300, y + 17, Font::Body, kOrange, Align::Right);
    }
}

void scrollBar(Canvas& c, int first, int count)
{
    if (count <= kVisibleRows) {
        return;
    }
    const int height = kVisibleRows * kRowHeight - 2;
    c.fillRect(313, rowTop(0), 3, height, kPanelAlt);
    c.fillRect(313, rowTop(0) + height * first / count, 3, height * kVisibleRows / count, kOrange);
}

namespace {

// Draws icon shapes in coordinates relative to the icon's centre.
struct IconPen {
    Canvas& c;
    int cx, cy;
    float scale;

    int at(int v) const { return lroundf(v * scale); }
    void rect(int x, int y, int w, int h, uint16_t colour) const
    {
        // Scaling both edges keeps neighbouring shapes touching
        c.fillRect(cx + at(x), cy + at(y), max(1, at(x + w) - at(x)), max(1, at(y + h) - at(y)),
                   colour);
    }
    void circle(int x, int y, int r, uint16_t colour) const
    {
        c.fillCircle(cx + at(x), cy + at(y), at(r), colour);
    }
};

}  // namespace

void icon(Canvas& c, Icon icon, int cx, int cy, float scale, uint16_t colour, uint16_t background)
{
    const IconPen pen = {c, cx, cy, scale};
    switch (icon) {
        case Icon::Assistant:
            c.fillRoundRect(cx - pen.at(13), cy - pen.at(8), pen.at(10), pen.at(16), pen.at(3),
                            colour);
            c.fillRoundRect(cx + pen.at(3), cy - pen.at(8), pen.at(10), pen.at(16), pen.at(3),
                            colour);
            break;
        case Icon::Home:
            c.fillTriangle(cx, cy - pen.at(13), cx - pen.at(14), cy, cx + pen.at(14), cy, colour);
            pen.rect(-9, 0, 18, 12, colour);
            pen.rect(-3, 4, 6, 8, background);
            break;
        case Icon::Music:
            pen.rect(-5, -12, 3, 20, colour);
            pen.rect(8, -12, 3, 17, colour);
            pen.rect(-5, -12, 16, 5, colour);
            pen.circle(-7, 8, 5, colour);
            pen.circle(6, 5, 5, colour);
            break;
        case Icon::Notes:
            pen.rect(-10, -13, 20, 26, colour);
            for (int i = 0; i < 4; ++i) {
                pen.rect(-6, -8 + i * 5, i == 3 ? 7 : 12, 2, background);
            }
            break;
        case Icon::Calendar:
            pen.rect(-13, -10, 26, 23, colour);
            pen.rect(-10, -3, 20, 13, background);
            pen.rect(-8, -13, 3, 5, colour);
            pen.rect(5, -13, 3, 5, colour);
            pen.rect(1, 2, 6, 5, colour);
            break;
        case Icon::Weather:
            pen.circle(5, -5, 7, colour);
            pen.circle(-5, 3, 8, background);
            pen.circle(-5, 4, 6, colour);
            pen.circle(4, 5, 5, colour);
            pen.rect(-6, 5, 12, 6, colour);
            break;
        case Icon::Focus:
            pen.circle(0, 2, 12, colour);
            pen.circle(0, 2, 9, background);
            pen.rect(-3, -14, 6, 3, colour);
            pen.rect(-1, -5, 2, 8, colour);
            pen.rect(-1, 2, 7, 2, colour);
            break;
        case Icon::Server:
            for (int i = 0; i < 3; ++i) {
                pen.rect(-13, -12 + i * 9, 26, 7, colour);
                pen.rect(-10, -10 + i * 9, 3, 3, background);
                pen.rect(1, -9 + i * 9, 9, 1, background);
            }
            break;
        case Icon::Tasks:
            for (int i = 0; i < 3; ++i) {
                pen.rect(-13, -12 + i * 9, 7, 7, colour);
                if (i > 0) {
                    pen.rect(-11, -10 + i * 9, 3, 3, background);
                }
                pen.rect(-2, -10 + i * 9, 15, 3, colour);
            }
            break;
        case Icon::Bell:
            pen.circle(0, -4, 8, colour);
            pen.rect(-8, -4, 17, 11, colour);
            pen.rect(-11, 6, 23, 3, colour);
            pen.circle(0, 11, 2, colour);
            break;
        case Icon::Settings:
            pen.rect(-3, -13, 6, 26, colour);
            pen.rect(-13, -3, 26, 6, colour);
            for (int dx = -1; dx <= 1; dx += 2) {
                for (int dy = -1; dy <= 1; dy += 2) {
                    pen.rect(dx * 8 - 2, dy * 8 - 2, 5, 5, colour);
                }
            }
            pen.circle(0, 0, 9, colour);
            pen.circle(0, 0, 4, background);
            break;
    }
}

}  // namespace ui
