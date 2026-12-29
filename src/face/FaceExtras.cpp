#include "face/FaceExtras.h"

#include <math.h>

#include "ui/Theme.h"

using namespace theme;

namespace {

constexpr float kPi = 3.14159265f;

// Repeats from 0 to 1. offset shifts it, also from 0 to 1.
float cycle(float t, float seconds, float offset = 0.0f)
{
    const float value = t / seconds + offset;
    return value - floorf(value);
}

// The same number from 0 to 1 for the same input
float scatter(uint32_t n)
{
    n = (n ^ 61) ^ (n >> 16);
    n *= 9;
    n ^= n >> 4;
    n *= 0x27d4eb2d;
    return ((n ^ (n >> 15)) & 1023) / 1023.0f;
}

uint16_t faded(uint16_t colour, float alpha) { return mix(colour, kBackground, alpha); }

// Draws in the face's own units, around the point between the eyes.
struct Pen {
    Canvas& c;
    float cx, cy, scale;

    int x(float value) const { return lroundf(cx + value * scale); }
    int y(float value) const { return lroundf(cy + value * scale); }
    void rect(float left, float top, float w, float h, uint16_t colour) const
    {
        const int x0 = x(left);
        const int y0 = y(top);
        c.fillRect(x0, y0, max(1, x(left + w) - x0), max(1, y(top + h) - y0), colour);
    }
    void frame(float left, float top, float w, float h, float thick, uint16_t colour) const
    {
        rect(left, top, w, thick, colour);
        rect(left, top + h - thick, w, thick, colour);
        rect(left, top, thick, h, colour);
        rect(left + w - thick, top, thick, h, colour);
    }
    void circle(float px, float py, float r, uint16_t colour) const
    {
        c.fillCircle(x(px), y(py), max(1, static_cast<int>(lroundf(r * scale))), colour);
    }
    void triangle(float ax, float ay, float bx, float by, float dx, float dy, uint16_t colour) const
    {
        c.fillTriangle(x(ax), y(ay), x(bx), y(by), x(dx), y(dy), colour);
    }
    void line(float x0, float y0, float x1, float y1, float thick, uint16_t colour) const
    {
        const float length = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
        if (thick * scale < 1.5f || length < 0.01f) {
            c.drawLine(x(x0), y(y0), x(x1), y(y1), colour);
            return;
        }
        const float nx = -(y1 - y0) / length * thick / 2.0f;
        const float ny = (x1 - x0) / length * thick / 2.0f;
        triangle(x0 + nx, y0 + ny, x0 - nx, y0 - ny, x1 + nx, y1 + ny, colour);
        triangle(x0 - nx, y0 - ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, colour);
    }

    void note(float px, float py, float size, uint16_t colour) const
    {
        circle(px, py, 4.5f * size, colour);
        rect(px + 2.0f * size, py - 17.0f * size, 2.5f * size, 17.0f * size, colour);
        rect(px + 2.0f * size, py - 17.0f * size, 9.0f * size, 4.0f * size, colour);
    }
    void heart(float px, float py, float r, uint16_t colour) const
    {
        circle(px - r * 0.5f, py - r * 0.3f, r * 0.56f, colour);
        circle(px + r * 0.5f, py - r * 0.3f, r * 0.56f, colour);
        triangle(px - r * 1.02f, py - r * 0.08f, px + r * 1.02f, py - r * 0.08f, px, py + r,
                 colour);
    }
    void drop(float px, float py, float r, uint16_t colour) const
    {
        circle(px, py, r, colour);
        triangle(px - r, py - r * 0.4f, px + r, py - r * 0.4f, px, py - r * 2.6f, colour);
    }
    void bolt(float px, float py, float size, uint16_t colour) const
    {
        triangle(px + 5 * size, py - 20 * size, px - 9 * size, py + 3 * size, px + 2 * size,
                 py + 3 * size, colour);
        triangle(px - 4 * size, py + 21 * size, px + 9 * size, py - 4 * size, px - 3 * size,
                 py - 4 * size, colour);
    }
    void cloud(float px, float py, uint16_t colour) const
    {
        circle(px - 16, py, 11, colour);
        circle(px, py - 7, 15, colour);
        circle(px + 17, py, 11, colour);
        rect(px - 18, py, 37, 11, colour);
    }
};

// Notes that rise on both sides and fade
void drawNotes(const Pen& pen, float t, float from, float spread)
{
    for (int i = 0; i < 4; ++i) {
        const float life = cycle(t, 3.0f, i * 0.25f);
        if (t < i * 0.4f) {
            continue;
        }
        const float side = i % 2 == 0 ? -1.0f : 1.0f;
        pen.note(side * (from + spread * scatter(i + 7)) + sinf(life * 9.0f + i) * 5.0f,
                 50.0f - life * 112.0f, 0.8f + 0.35f * scatter(i), faded(kAmber, 1.0f - life * life));
    }
}

void drawRain(const Pen& pen, float t, bool umbrella)
{
    for (int i = 0; i < 22; ++i) {
        const float px = -124.0f + 11.5f * i + 8.0f * scatter(i);
        const float py = -84.0f + 172.0f * cycle(t, 0.75f + 0.3f * scatter(i + 40), scatter(i + 90));
        if (umbrella && fabsf(px) < 88.0f && py > -66.0f) {
            continue;
        }
        pen.rect(px, py, 3.0f, 13.0f, kAmber);
    }
}

void drawUmbrella(const Pen& pen, float t)
{
    constexpr float kHalf = 86.0f;
    const float sway = sinf(t * 1.7f) * 3.0f;
    const int left = pen.x(-kHalf + sway);
    const int right = pen.x(kHalf + sway);
    for (int px = left; px <= right; ++px) {
        const float part = 2.0f * (px - left) / max(1, right - left) - 1.0f;  // -1 to 1
        const float top = -50.0f - 32.0f * sqrtf(max(0.0f, 1.0f - part * part));
        // Four arcs along the edge
        const float bottom = -44.0f - 6.0f * fabsf(sinf((part + 1.0f) * kPi * 2.0f));
        const int panelIndex = min(3, static_cast<int>((part + 1.0f) * 2.0f));
        pen.c.fillRect(px, pen.y(top), 1, max(1, pen.y(bottom) - pen.y(top)),
                       panelIndex % 2 == 0 ? kOrange : kAmber);
    }
    pen.rect(-1.5f + sway, -90.0f, 3.0f, 9.0f, kOrange);
}

}  // namespace

void drawFaceExtras(Canvas& c, Expression expression, uint32_t elapsed, int cx, int cy, float scale)
{
    const Pen pen = {c, static_cast<float>(cx), static_cast<float>(cy), scale};
    const float t = elapsed / 1000.0f;

    switch (expression) {
        case Expression::Thinking:
            for (int i = 0; i < 3; ++i) {
                const float pulse = 0.5f + 0.5f * sinf(t * 6.0f - i * 0.9f);
                pen.circle((i - 1) * 20, 48, 2.5f + 3.0f * pulse, kOrange);
            }
            break;

        case Expression::Sleeping:
            // Three Zs drift up from the right eye, growing and fading
            for (int i = 0; i < 3; ++i) {
                if (elapsed < 900 + i * 1200u) {
                    continue;
                }
                const float life = cycle(t, 3.6f, i / 3.0f);
                const float size = 5.0f + 8.0f * life;
                const float px = 92.0f + 24.0f * life;
                const float py = 2.0f - 46.0f * life;
                const uint16_t colour = faded(kOrange, 1.0f - life * 0.85f);
                pen.rect(px, py, size, 2, colour);
                pen.rect(px, py + size, size, 2, colour);
                pen.line(px + size - 1, py + 1, px + 1, py + size + 1, 2, colour);
            }
            break;

        case Expression::LowBattery:
            if (elapsed % 1200 < 800) {
                pen.frame(-15, -8, 30, 15, 2, kRed);
                pen.rect(15, -3, 3, 5, kRed);
                pen.rect(-12, -5, 5, 9, kRed);
            }
            break;

        // ---- Antics ----

        case Expression::Pondering: {
            // A thought bubble whose thoughts change
            const float grow = min(1.0f, t * 1.6f);
            pen.circle(84, -34, 3 * grow, kOrange);
            pen.circle(93, -45, 5 * grow, kOrange);
            if (t < 0.6f) {
                break;
            }
            const float float_ = sinf(t * 2.0f) * 2.0f;
            pen.circle(98, -62 + float_, 15, kOrange);
            pen.circle(114, -62 + float_, 15, kOrange);
            pen.rect(98, -77 + float_, 16, 30, kOrange);
            const float py = -62 + float_;
            switch (static_cast<int>(t / 1.3f) % 5) {
                case 0: pen.heart(106, py, 9, kBackground); break;
                case 1: pen.bolt(106, py, 0.55f, kBackground); break;
                case 2: pen.note(103, py + 7, 0.95f, kBackground); break;
                case 3:
                    for (int i = 0; i < 3; ++i) {
                        pen.circle(97 + i * 9, py, 2.5f, kBackground);
                    }
                    break;
                default:
                    pen.rect(104, py - 10, 4, 12, kBackground);
                    pen.rect(104, py + 5, 4, 4, kBackground);
                    break;
            }
            break;
        }

        case Expression::Derp: {
            const float length = 15.0f + 3.0f * sinf(t * 5.0f);
            pen.rect(6, 50, 16, length - 4, kAmber);
            pen.circle(14, 46 + length, 8, kAmber);
            pen.rect(13, 52, 2, length - 7, kOrange);
            break;
        }

        case Expression::Whistling:
            for (int i = 0; i < 2; ++i) {
                const float life = cycle(t, 2.2f, i * 0.5f);
                if (t > i * 1.1f) {
                    pen.note(26 + life * 62, 46 - life * 34 + sinf(life * 10) * 5, 1.0f,
                             faded(kAmber, 1.0f - life * life));
                }
            }
            break;

        case Expression::Dizzy:
            for (int i = 0; i < 4; ++i) {
                const float angle = t * 4.0f + i * kPi / 2.0f;
                const float px = cosf(angle) * 72.0f;
                const float py = -50.0f + sinf(angle) * 12.0f;
                const uint16_t colour = sinf(angle) > 0.0f ? kAmber : kTextMuted;
                pen.rect(px - 7, py - 1.5f, 14, 3, colour);
                pen.rect(px - 1.5f, py - 7, 3, 14, colour);
            }
            break;

        case Expression::Love: {
            const float beat = 1.0f + 0.13f * fabsf(sinf(t * 4.5f));
            pen.heart(-62, 0, 27 * beat, kOrange);
            pen.heart(62, 0, 27 * beat, kOrange);
            for (int i = 0; i < 3; ++i) {
                const float life = cycle(t, 2.4f, i / 3.0f);
                if (t > i * 0.8f) {
                    pen.heart((i - 1) * 46 + sinf(life * 8 + i) * 6, 30 - life * 100, 6 + 3 * life,
                              faded(kAmber, 1.0f - life));
                }
            }
            break;
        }

        case Expression::Glitch: {
            const uint32_t frame = elapsed / 90;
            for (int i = 0; i < 6; ++i) {
                if (scatter(frame * 7 + i) > 0.45f) {
                    pen.rect(-110 + 180 * scatter(frame * 13 + i), -44 + 100 * scatter(frame * 5 + i),
                             12 + 46 * scatter(frame * 3 + i), 4,
                             i % 3 == 0 ? kBackground : i % 3 == 1 ? kAmber : kOrange);
                }
            }
            break;
        }

        case Expression::Bubblegum: {
            constexpr float kPop = 2.6f;
            if (t < kPop) {
                const float part = t / kPop;
                const float r = 4 + 27 * part * part + sinf(t * 14) * 0.8f;
                pen.circle(0, 48, r, kAmber);
                pen.circle(-r * 0.35f, 48 - r * 0.4f, r * 0.17f + 0.5f, kText);
            } else if (t < kPop + 0.35f) {
                for (int i = 0; i < 8; ++i) {
                    const float angle = i * kPi / 4.0f;
                    const float from = 14 + (t - kPop) * 70;
                    pen.line(cosf(angle) * from, 48 + sinf(angle) * from, cosf(angle) * (from + 11),
                             48 + sinf(angle) * (from + 11), 3, kAmber);
                }
            }
            break;
        }

        // ---- Weather ----

        case Expression::Cold: {
            // Breath that drifts away
            const float life = cycle(t, 2.4f);
            if (life < 0.8f) {
                const uint16_t colour = faded(kAmber, 0.8f * (1.0f - life / 0.8f));
                pen.circle(34 + life * 44, 50 - life * 12, 3 + life * 8, colour);
                pen.circle(44 + life * 52, 46 - life * 18, 2 + life * 6, colour);
            }
            break;
        }

        case Expression::Cosy: {
            const float bob = sinf(t * 2.2f) * 2.0f;
            c.fillRoundRect(pen.x(-60), pen.y(-74), max(1, pen.x(60) - pen.x(-60)),
                            max(1, pen.y(-34) - pen.y(-74)), max(1, pen.y(-52) - pen.y(-74)),
                            kOrange);
            for (int i = -2; i <= 2; ++i) {
                pen.rect(i * 21 - 2, -70, 4, 24, kSelection);
            }
            pen.rect(-74, -46, 148, 14, kAmber);
            pen.circle(bob, -78, 9, kAmber);
            break;
        }

        case Expression::Rainy:
            drawRain(pen, t, true);
            drawUmbrella(pen, t);
            break;

        case Expression::Snowy: {
            for (int i = 0; i < 13; ++i) {
                const float fall = cycle(t, 4.5f + 3.0f * scatter(i), scatter(i + 50));
                const float px = -122 + 20 * i + sinf(t * 1.3f + i * 2.0f) * 8;
                const float py = -86 + 172 * fall;
                pen.rect(px - 4, py - 1, 8, 2, kText);
                pen.rect(px - 1, py - 4, 2, 8, kText);
            }
            // It settles on the eyes
            const float depth = min(9.0f, t * 1.5f);
            for (int side = -1; side <= 1; side += 2) {
                pen.rect(side * 62 - 19, -25 - depth, 38, depth + 3, kText);
                pen.rect(side * 62 - 23, -25 - depth * 0.5f, 46, depth * 0.5f + 3, kText);
            }
            break;
        }

        case Expression::Sweating:
            for (int i = 0; i < 2; ++i) {
                const float life = cycle(t, 1.9f, i * 0.45f);
                pen.drop(i == 0 ? -100 : 101, -34 + life * 80, 5.5f * min(1.0f, life * 4),
                         faded(kText, life < 0.75f ? 1.0f : (1.0f - life) * 4));
            }
            break;

        case Expression::Melting:
            for (int i = 0; i < 4; ++i) {
                const float px = (i < 2 ? -62 : 62) + (i % 2 == 0 ? -12 : 10);
                const float length = 10 + 26 * cycle(t, 3.4f, scatter(i * 3 + 2));
                pen.rect(px - 4, 22, 8, length, kOrange);
                pen.circle(px, 22 + length, 5, kOrange);
            }
            break;

        case Expression::Sunny: {
            // The eyes are the glasses. The bridge, the arms and a glint make them so.
            pen.rect(-30, -14, 60, 6, kOrange);
            pen.rect(-108, -14, 14, 6, kOrange);
            pen.rect(94, -14, 14, 6, kOrange);
            const float glint = cycle(t, 3.0f) * 3.0f;
            if (glint < 1.0f) {
                for (int side = -1; side <= 1; side += 2) {
                    const float px = side * 62 - 22 + glint * 40;
                    pen.line(px - 5, 12, px + 7, -14, 5, kText);
                }
            }
            pen.circle(104, -56, 12, kAmber);
            for (int i = 0; i < 8; ++i) {
                const float angle = t * 0.7f + i * kPi / 4.0f;
                pen.line(104 + cosf(angle) * 17, -56 + sinf(angle) * 17, 104 + cosf(angle) * 24,
                         -56 + sinf(angle) * 24, 3, kAmber);
            }
            break;
        }

        case Expression::Cloudy:
            pen.cloud(-90 + 180 * (0.5f + 0.5f * sinf(t * 0.6f)), -56, kTextDim);
            pen.cloud(96 - 170 * (0.5f + 0.5f * sinf(t * 0.37f + 1.0f)), -66, kTextMuted);
            break;

        case Expression::Windy:
            for (int i = 0; i < 7; ++i) {
                const float life = cycle(t, 0.9f + 0.7f * scatter(i), scatter(i + 20));
                const float length = 26 + 34 * scatter(i + 60);
                pen.rect(-140 + life * 260, -76 + i * 24, length * sinf(life * kPi), 2.5f,
                         i % 2 == 0 ? kTextDim : kText);
            }
            break;

        case Expression::Stormy: {
            drawRain(pen, t, false);
            const float flash = cycle(t, 2.7f) * 2.7f;
            if (flash < 0.16f || (flash > 0.28f && flash < 0.55f)) {
                pen.bolt(static_cast<int>(t / 2.7f) % 2 == 0 ? 108 : -108, -46, 1.5f, kText);
            }
            break;
        }

        case Expression::Moonlit: {
            const float bob = sinf(t * 0.9f) * 2.0f;
            pen.circle(106, -58 + bob, 19, kAmber);
            pen.circle(97, -64 + bob, 16, kBackground);  // Leaves a crescent
            static const int8_t kStars[][2] = {{-112, -62}, {-72, -76}, {-14, -70},
                                               {44, -78},   {-124, -8}, {122, 10}};
            for (int i = 0; i < 6; ++i) {
                // Each one twinkles at its own pace
                const float life = cycle(t, 2.0f + 2.0f * scatter(i + 7), scatter(i + 30));
                const float r = 2.0f + 4.0f * sinf(life * kPi);
                const float px = kStars[i][0];
                const float py = kStars[i][1];
                pen.rect(px - r, py - 1, 2 * r, 2, kText);
                pen.rect(px - 1, py - r, 2, 2 * r, kText);
            }
            break;
        }

        // ---- Focus and breaks ----

        case Expression::Reading: {
            for (int side = -1; side <= 1; side += 2) {
                pen.frame(side * 62 - 34, -32, 68, 62, 5, kAmber);
            }
            pen.rect(-28, -10, 56, 5, kAmber);
            // A book, whose page turns
            pen.rect(-38, 48, 36, 24, kOrange);
            pen.rect(2, 48, 36, 24, kOrange);
            for (int i = 0; i < 3; ++i) {
                pen.rect(-33, 53 + i * 6, 26, 2, kBackground);
                pen.rect(7, 53 + i * 6, 26, 2, kBackground);
            }
            const float turn = cycle(t, 4.4f) * 4.4f - 3.9f;
            if (turn > 0.0f) {
                const float at = 38 - turn * 2 * 76;
                pen.triangle(0, 48, 0, 72, at, 42, kAmber);
                pen.triangle(0, 72, at, 42, at, 66, kAmber);
            }
            break;
        }

        case Expression::WorkingOut: {
            pen.rect(-88, -44, 176, 9, kText);
            const float flap = sinf(t * 7) * 4;
            pen.triangle(86, -42, 104, -52 + flap, 100, -36 + flap, kText);
            for (int side = -1; side <= 1; side += 2) {
                const float lift = fabsf(sinf(t * 1.8f + (side > 0 ? kPi / 2.0f : 0.0f)));
                const float py = 58 - 34 * lift;
                pen.rect(side * 102 - 15, py - 2, 30, 5, kText);
                for (int end = -1; end <= 1; end += 2) {
                    pen.rect(side * 102 + end * 12 - 3, py - 10, 7, 21, kAmber);
                }
            }
            const float life = cycle(t, 2.3f);
            pen.drop(-34, -26 + life * 50, 4, faded(kText, 1.0f - life));
            break;
        }

        case Expression::Coffee: {
            // Every few seconds the cup goes to the mouth
            const float phase = cycle(t, 5.5f) * 5.5f;
            const float sip = constrain(min(phase - 3.0f, 5.3f - phase) * 2.5f, 0.0f, 1.0f);
            const float px = 74 - 72 * sip;
            const float py = 44 - 2 * sip;
            pen.frame(px + 12, py + 6, 14, 14, 3.5f, kAmber);
            pen.rect(px - 17, py, 33, 27, kAmber);
            pen.rect(px - 17, py + 6, 33, 3, kOrange);
            pen.rect(px - 13, py + 27, 25, 3, kAmber);
            if (sip < 0.3f) {
                for (int i = 0; i < 3; ++i) {
                    for (int k = 0; k < 5; ++k) {
                        pen.circle(px - 10 + i * 10 + sinf(t * 4 + k * 0.9f + i) * 2.5f,
                                   py - 5 - k * 4, 1.4f, faded(kText, 0.9f - k * 0.16f));
                    }
                }
            }
            break;
        }

        // ---- Music ----

        case Expression::Jamming:
        case Expression::Dancing:
            drawNotes(pen, t, 98, 18);
            break;

        case Expression::Headphones: {
            const float bob = fabsf(sinf(t * kPi * 1.6f)) * -5.0f;
            for (int i = 0; i <= 90; ++i) {
                const float angle = i * kPi / 90.0f;
                pen.circle(cosf(angle) * 102, bob - 12 - sinf(angle) * 52, 3.5f, kAmber);
            }
            for (int side = -1; side <= 1; side += 2) {
                pen.rect(side * 104 - 9, bob - 20, 18, 44, kOrange);
                pen.rect(side * 97 - 4, bob - 14, 8, 32, kAmber);
            }
            break;
        }

        case Expression::Singing: {
            drawNotes(pen, t, 98, 18);
            const float sway = sinf(t * 3.0f) * 3.0f;
            pen.line(46 + sway, 62, 62 + sway, 82, 8, kTextDim);
            pen.circle(42 + sway, 56, 10, kText);
            pen.rect(34 + sway, 55, 16, 2, kTextMuted);
            break;
        }

        // ---- Calendar and notes ----

        case Expression::Planning: {
            // A calendar with a day that blinks. The page flips every few seconds.
            const float flip = cycle(t, 5.0f) * 5.0f - 4.6f;
            pen.rect(-34, 40, 68, 44, kOrange);
            pen.rect(-22, 35, 5, 9, kAmber);
            pen.rect(17, 35, 5, 9, kAmber);
            pen.rect(-30, 50, 60, 30, kBackground);
            const int today = static_cast<int>(t / 5.0f) * 5 % 14 + 2;
            for (int day = 0; day < 15; ++day) {
                const float px = -27 + day % 5 * 11.5f;
                const float py = 53 + day / 5 * 9;
                if (day == today) {
                    if (elapsed % 700 < 450) {
                        pen.rect(px - 1.5f, py - 1.5f, 11, 8, kText);
                    }
                } else {
                    pen.rect(px, py, 8, 5, kTextMuted);
                }
            }
            if (flip > 0.0f) {
                const float height = 30 * (1.0f - flip / 0.4f);
                pen.rect(-30, 50, 60, height, kAmber);
            }
            break;
        }

        case Expression::Writing: {
            // Two lines of scribble that the pencil fills in
            const float at = cycle(t, 5.6f) * 2.0f;
            const int row = static_cast<int>(at);
            const float part = min(1.0f, (at - row) * 1.12f);
            const auto wave = [](float px) { return sinf(px * 0.55f) * 3.5f * sinf(px * 0.09f + 1); };
            for (int i = 0; i <= row; ++i) {
                const float end = -56 + 112 * (i < row ? 1.0f : part);
                for (float px = -56; px < end; px += 2.0f) {
                    pen.rect(px, 63 + i * 13 + wave(px + i * 40), 2.4f, 2.4f, kTextDim);
                }
            }
            const float px = -56 + 112 * part;
            const float py = 63 + row * 13 + wave(px + row * 40);
            pen.triangle(px, py + 1, px + 9, py - 5, px + 4, py - 10, kText);
            pen.line(px + 6, py - 7, px + 28, py - 32, 8, kAmber);
            pen.line(px + 28, py - 32, px + 32, py - 37, 8, kText);
            break;
        }

        default:
            break;
    }
}
