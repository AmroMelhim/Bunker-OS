#include "face/FaceEngine.h"

#include <math.h>

#include "ui/Theme.h"

namespace {

constexpr float kEyeSpacing = 62.0f;  // From the centre to each eye
constexpr float kMouthY = 48.0f;
constexpr uint32_t kBlinkMs = 120;
constexpr uint32_t kWakeMs = 1300;
constexpr uint32_t kYawnMs = 2200;
constexpr uint32_t kBoredAfterMs = 40000;
constexpr float kPi = 3.14159265f;

float clamp01(float value) { return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value; }

// True once "at" has been reached, also when millis() wraps around.
bool reached(uint32_t now, uint32_t at) { return static_cast<int32_t>(now - at) >= 0; }

uint16_t blend(uint16_t over, uint16_t under, float alpha)
{
    const int a = static_cast<int>(alpha * 32.0f);
    const int r = ((over >> 11) * a + (under >> 11) * (32 - a)) >> 5;
    const int g = (((over >> 5) & 63) * a + ((under >> 5) & 63) * (32 - a)) >> 5;
    const int b = ((over & 31) * a + (under & 31) * (32 - a)) >> 5;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

}  // namespace

const char* expressionName(Expression expression)
{
    static const char* const kNames[] = {"IDLE",     "LISTENING", "THINKING", "SPEAKING", "JAMMING",
                                         "SLEEPING", "WAKING",    "HAPPY",    "CONFUSED", "ANNOYED",
                                         "SURPRISED", "ERROR",    "TIRED",    "LOW BATTERY", "FOCUSED"};
    return expression < Expression::Count ? kNames[static_cast<int>(expression)] : "";
}

void FaceEngine::begin(uint32_t now)
{
    _now = _activityAt = _expressionSince = now;
    _wakingUntil = now + kWakeMs;
    _nextBlinkAt = now + 3000;
    _nextGazeAt = now + 4000;
    _nextYawnAt = now + kBoredAfterMs;
    _yawnUntil = now;
    _pose = target(now, FaceInputs());
    _pose.left.h = _pose.right.h = 4.0f;
    _open = 1.0f;
}

void FaceEngine::noteActivity(uint32_t now)
{
    if (_expression == Expression::Sleeping && _forced == Expression::Count) {
        _wakingUntil = now + kWakeMs;
    }
    _activityAt = now;
    _nextYawnAt = now + kBoredAfterMs;
    _yawnUntil = now;
}

void FaceEngine::react(Expression expression, uint32_t durationMs)
{
    _reaction = expression;
    _reactionUntil = millis() + durationMs;
}

Expression FaceEngine::choose(uint32_t now, const FaceInputs& inputs)
{
    if (_reaction != Expression::Count && reached(now, _reactionUntil)) {
        _reaction = Expression::Count;
    }
    if (_forced != Expression::Count) return _forced;
    if (inputs.listening) return Expression::Listening;
    if (inputs.thinking) return Expression::Thinking;
    if (inputs.speaking) return Expression::Speaking;
    if (_reaction != Expression::Count) return _reaction;
    if (!reached(now, _wakingUntil)) return Expression::Waking;
    if (inputs.music) return Expression::Jamming;
    if (inputs.maySleep && inputs.sleepAfterMs > 0 && now - _activityAt >= inputs.sleepAfterMs) {
        return Expression::Sleeping;
    }
    if (inputs.lowBattery) return Expression::LowBattery;
    if (inputs.focused) return Expression::Focused;
    return Expression::Idle;
}

void FaceEngine::updateIdle(uint32_t now, bool motion)
{
    if (reached(now, _nextBlinkAt + kBlinkMs)) {
        // One blink in five is a double blink
        _nextBlinkAt = now + (random(5) == 0 ? 130 : random(2200, 6000));
    }
    if (!motion || _expression != Expression::Idle) {
        _gazeX = _gazeY = 0.0f;
        _nextGazeAt = now + 1500;
        return;
    }
    if (reached(now, _nextGazeAt)) {
        const bool looking = _gazeX != 0.0f || _gazeY != 0.0f;
        const int choice = random(6);
        _gazeX = looking ? 0.0f : choice < 2 ? -22.0f : choice < 4 ? 22.0f : 0.0f;
        _gazeY = !looking && choice == 4 ? -14.0f : 0.0f;
        _nextGazeAt = now + (looking ? random(2500, 7000) : random(500, 1500));
    }
    if (reached(now, _nextYawnAt)) {
        _yawnUntil = now + kYawnMs;
        _nextYawnAt = now + random(20000, 45000);
    }
}

FaceEngine::Pose FaceEngine::target(uint32_t now, const FaceInputs& inputs)
{
    (void)inputs;
    const float t = (now - _expressionSince) / 1000.0f;
    const Eye normal = {0, 0, 46, 50, 10, 0, 0, 0, 0, 0};
    Pose pose = {normal, normal, 1.0f, 1.0f, 0.0f, 0.0f};
    Eye& left = pose.left;
    Eye& right = pose.right;

    switch (_expression) {
        case Expression::Idle:
            left.x = right.x = _gazeX;
            left.y = right.y = _gazeY;
            // The eye on the side it looks to grows a little
            left.h += _gazeX < 0.0f ? 5.0f : 0.0f;
            right.h += _gazeX > 0.0f ? 5.0f : 0.0f;
            if (!reached(now, _yawnUntil)) {
                left.h = right.h = 12.0f;
                left.r = right.r = 6.0f;
                left.y = right.y = 4.0f;
                pose.mouthOpen = 24.0f;
                pose.mouthWidth = 0.55f;
            }
            break;

        case Expression::Listening:
            left.w = right.w = 52.0f;
            left.h = right.h = 58.0f;
            left.r = right.r = 13.0f;
            break;

        case Expression::Thinking: {
            const float side = fmodf(t, 3.2f) < 1.6f ? 1.0f : -1.0f;
            left.x = right.x = 14.0f * side;
            left.y = right.y = -8.0f;
            right.w = 42.0f;
            right.h = 30.0f;
            pose.mouth = 0.0f;
            break;
        }

        case Expression::Speaking:
            left.y = right.y = -_level / 14.0f;
            left.h = right.h = 50.0f + sinf(t * 3.0f) * 2.0f;
            break;

        case Expression::Jamming: {
            const float beat = t * 2.0f * kPi;  // One head tilt a second
            const float tilt = sinf(beat);
            const float bounce = fabsf(tilt) * -9.0f;
            left.y = bounce + tilt * 7.0f;
            right.y = bounce - tilt * 7.0f;
            left.x = right.x = tilt * 9.0f;
            left.tilt = right.tilt = tilt * -0.16f;
            left.smile = right.smile = 0.55f;
            pose.mouthCurve = 5.0f;
            pose.mouthOpen = 6.0f + 6.0f * fabsf(cosf(beat));
            break;
        }

        case Expression::Sleeping: {
            const float breath = sinf(t * 1.6f);
            left.h = right.h = 6.0f;
            left.r = right.r = 3.0f;
            left.w = right.w = 48.0f;
            left.y = right.y = 12.0f + breath * 2.5f;
            pose.mouthWidth = 0.4f;
            pose.mouthOpen = 3.0f + breath * 2.0f;
            break;
        }

        case Expression::Waking: {
            // Half open, a sleepy close, then fully open
            const float phase = t * 1000.0f / kWakeMs;
            const float height = phase < 0.2f ? 5.0f : phase < 0.5f ? 24.0f : phase < 0.65f ? 6.0f : 50.0f;
            left.h = right.h = height;
            left.r = right.r = fminf(10.0f, height / 2.0f);
            left.y = right.y = height < 40.0f ? 6.0f : 0.0f;
            break;
        }

        case Expression::Happy:
            left.smile = right.smile = 1.0f;
            left.y = right.y = -3.0f + sinf(t * 9.0f) * 2.0f;
            pose.mouthCurve = 9.0f;
            break;

        case Expression::Confused:
            left.h = 54.0f;
            left.y = -4.0f;
            right.w = 38.0f;
            right.h = 30.0f;
            right.y = 6.0f;
            right.tilt = 0.18f;
            left.x = right.x = sinf(t * 2.5f) * 5.0f;
            pose.mouthCurve = -4.0f;
            pose.mouthWidth = 0.7f;
            break;

        case Expression::Annoyed:
            left.slant = right.slant = 0.55f;
            left.lid = right.lid = 0.28f;
            left.y = right.y = 3.0f;
            pose.mouthCurve = -7.0f;
            break;

        case Expression::Surprised:
            left.w = right.w = 52.0f;
            left.h = right.h = 66.0f;
            left.r = right.r = 26.0f;
            left.y = right.y = -5.0f;
            pose.mouthWidth = 0.45f;
            pose.mouthOpen = 16.0f;
            break;

        case Expression::Error:
            left.cross = right.cross = 1.0f;
            left.x = right.x = t < 0.5f ? sinf(t * 45.0f) * 6.0f : 0.0f;
            pose.mouthCurve = -8.0f;
            break;

        case Expression::Tired:
        case Expression::LowBattery:
            left.lid = right.lid = 0.48f + 0.08f * sinf(t * 1.2f);
            left.slant = right.slant = -0.3f;
            left.y = right.y = 5.0f;
            pose.mouthCurve = -3.0f;
            pose.mouthWidth = 0.8f;
            break;

        case Expression::Focused:
            // Narrowed eyes on the work, drifting slowly as if reading
            left.lid = right.lid = 0.36f;
            left.x = right.x = sinf(t * 0.7f) * 5.0f;
            left.y = right.y = 3.0f;
            pose.mouthWidth = 0.7f;
            break;

        case Expression::Count:
            break;
    }
    return pose;
}

void FaceEngine::update(uint32_t now, const FaceInputs& inputs)
{
    const float step = min<uint32_t>(now - _now, 100) / 1000.0f;
    _now = now;

    const Expression next = choose(now, inputs);
    if (next != _expression) {
        _expression = next;
        _expressionSince = now;
    }
    updateIdle(now, inputs.idleMotion);

    // Every part of the pose glides to its target, so expressions blend into each other.
    const Pose goal = target(now, inputs);
    static_assert(sizeof(Pose) == 24 * sizeof(float), "Pose must hold only floats");
    float* value = reinterpret_cast<float*>(&_pose);
    const float* wanted = reinterpret_cast<const float*>(&goal);
    const float follow = 1.0f - expf(-step * 13.0f);
    float change = 0.0f;
    for (size_t i = 0; i < sizeof(Pose) / sizeof(float); ++i) {
        const float delta = (wanted[i] - value[i]) * follow;
        value[i] += delta;
        change = max(change, fabsf(delta));
    }

    const bool canBlink = _expression != Expression::Sleeping && _expression != Expression::Waking &&
                          _expression != Expression::Happy && _expression != Expression::Error &&
                          _expression != Expression::Jamming;
    const float open = canBlink && reached(now, _nextBlinkAt) ? 0.0f : 1.0f;
    const float blink = (open - _open) * (1.0f - expf(-step * 32.0f));
    _open += blink;

    const bool audio = inputs.listening || inputs.speaking || _forced == Expression::Listening ||
                       _forced == Expression::Speaking;
    float level = inputs.levelPercent;
    if (audio && !inputs.listening && !inputs.speaking) {
        level = 45.0f + 40.0f * sinf(now * 0.011f) * sinf(now * 0.0037f);  // Face test only
    }
    _level += ((audio ? level : 0.0f) - _level) * (1.0f - expf(-step * 18.0f));

    const bool extras = _expression == Expression::Thinking ||
                        _expression == Expression::Sleeping ||
                        _expression == Expression::LowBattery;
    _moving = audio || extras || change > 0.02f || fabsf(blink) > 0.005f;
}

// Draws one eye from its distance field: each pixel's distance to the outline gives a smooth,
// antialiased edge for every shape, including the in-between ones.
void FaceEngine::drawEye(Canvas& c, const Eye& eye, float inner, float cx, float cy, float scale,
                         float open, uint16_t background)
{
    const float width = eye.w;
    const float height = max(4.0f, eye.h * open);
    const float halfW = width / 2.0f;
    const float halfH = height / 2.0f;
    const float radius = min(eye.r, min(halfW, halfH));
    const float cosT = cosf(eye.tilt);
    const float sinT = sinf(eye.tilt);
    const float arcRadius = width * 0.62f;
    const float arcY = halfH + arcRadius - eye.smile * height * 0.62f;
    const float crossSize = 19.0f;
    const float reach = (max(max(halfW, halfH), eye.cross > 0.01f ? crossSize + 7.0f : 0.0f) +
                         fabsf(eye.tilt) * 12.0f) * scale + 1.5f;

    const int x0 = max(0, static_cast<int>(cx - reach));
    const int x1 = min(theme::kWidth - 1, static_cast<int>(cx + reach) + 1);
    const int y0 = max(0, static_cast<int>(cy - reach));
    const int y1 = min(theme::kHeight - 1, static_cast<int>(cy + reach) + 1);
    for (int py = y0; py <= y1; ++py) {
        const float dy = (py + 0.5f - cy) / scale;
        for (int px = x0; px <= x1; ++px) {
            const float dx = (px + 0.5f - cx) / scale;
            const float x = dx * cosT + dy * sinT;
            const float y = dy * cosT - dx * sinT;

            const float qx = fabsf(x) - halfW + radius;
            const float qy = fabsf(y) - halfH + radius;
            float distance = qx > 0.0f && qy > 0.0f ? sqrtf(qx * qx + qy * qy) - radius
                                                    : max(qx, qy) - radius;
            if (eye.lid > 0.005f || fabsf(eye.slant) > 0.005f) {
                const float lidY =
                    -halfH + (eye.lid + eye.slant * inner * x / width) * height;
                distance = max(distance, lidY - y);
            }
            if (eye.smile > 0.01f) {
                const float ay = y - arcY;
                distance = max(distance, arcRadius - sqrtf(x * x + ay * ay));
            }
            if (eye.cross > 0.01f) {
                const float along = min(crossSize * 1.4142f, (fabsf(x) + fabsf(y)) * 0.7071f);
                const float ex = fabsf(x) - along * 0.7071f;
                const float ey = fabsf(y) - along * 0.7071f;
                const float cross = sqrtf(ex * ex + ey * ey) - 5.5f;
                distance += (cross - distance) * eye.cross;
            }

            const float alpha = clamp01(0.5f - distance * scale);
            if (alpha > 0.03f) {
                c.drawPixel(px, py, alpha > 0.97f ? theme::kOrange
                                                  : blend(theme::kOrange, background, alpha));
            }
        }
    }
}

void FaceEngine::draw(Canvas& c, int cx, int cy, float scale, uint16_t background) const
{
    drawEye(c, _pose.left, 1.0f, cx + (_pose.left.x - kEyeSpacing) * scale,
            cy + _pose.left.y * scale, scale, _open, background);
    drawEye(c, _pose.right, -1.0f, cx + (_pose.right.x + kEyeSpacing) * scale,
            cy + _pose.right.y * scale, scale, _open, background);

    if (_pose.mouth > 0.05f) {
        const int width = max(1, static_cast<int>(lroundf(6.0f * scale * _pose.mouthWidth)));
        for (int i = -4; i <= 4; ++i) {
            const float falloff = 1.0f - i * i / 20.0f;
            const float size =
                (4.0f + (_pose.mouthOpen + _level * 0.24f) * falloff) * scale * _pose.mouth;
            const float x = cx + (i * 8.0f * _pose.mouthWidth + _pose.left.x * 0.5f) * scale;
            const float y = cy + (kMouthY + _pose.mouthCurve * (0.5f - i * i / 16.0f)) * scale;
            const int height = max(1, static_cast<int>(lroundf(size)));
            c.fillRect(lroundf(x) - width / 2, lroundf(y) - height / 2, width, height,
                       theme::kOrange);
        }
    }
    drawExtras(c, cx, cy, scale);
}

void FaceEngine::drawExtras(Canvas& c, int cx, int cy, float scale) const
{
    const uint32_t elapsed = _now - _expressionSince;
    if (_expression == Expression::Thinking) {
        for (int i = 0; i < 3; ++i) {
            const float pulse = 0.5f + 0.5f * sinf(elapsed * 0.006f - i * 0.9f);
            const int radius = lroundf((2.5f + 3.0f * pulse) * scale);
            c.fillCircle(cx + lroundf((i - 1) * 20 * scale), cy + lroundf(kMouthY * scale), radius,
                         theme::kOrange);
        }
    } else if (_expression == Expression::Sleeping) {
        // Three Zs drift up from the right eye, growing and fading
        for (int i = 0; i < 3; ++i) {
            const float life = fmodf(elapsed / 3600.0f + i / 3.0f, 1.0f);
            if (elapsed < 900 + i * 1200u) {
                continue;
            }
            const int size = lroundf((5.0f + 8.0f * life) * scale);
            const int x = cx + lroundf((92.0f + 24.0f * life) * scale);
            const int y = cy + lroundf((2.0f - 46.0f * life) * scale);
            const uint16_t colour = blend(theme::kOrange, theme::kBackground, 1.0f - life * 0.85f);
            const int line = max(1, static_cast<int>(lroundf(2.0f * scale)));
            c.fillRect(x, y, size, line, colour);
            c.fillRect(x, y + size, size, line, colour);
            for (int k = 0; k < line; ++k) {
                c.drawLine(x + size - 1 - k, y, x + line - 1 - k, y + size, colour);
            }
        }
    } else if (_expression == Expression::LowBattery && elapsed % 1200 < 800) {
        const int w = lroundf(30 * scale);
        const int h = lroundf(15 * scale);
        const int x = cx - w / 2;
        const int y = cy - lroundf(8 * scale);
        c.drawRect(x, y, w, h, theme::kRed);
        c.fillRect(x + w, y + h / 3, max(1, w / 10), h / 3, theme::kRed);
        c.fillRect(x + 2, y + 2, max(1, w / 6), h - 4, theme::kRed);
    }
}

void FaceEngine::drawMini(Canvas& c, int cx, int cy, uint16_t background) const
{
    constexpr float kScale = 0.2f;
    // The eyes sit closer together than on the full face, so they stay readable.
    drawEye(c, _pose.left, 1.0f, cx - 8 + _pose.left.x * kScale * 0.6f,
            cy + _pose.left.y * kScale, kScale, _open, background);
    drawEye(c, _pose.right, -1.0f, cx + 8 + _pose.right.x * kScale * 0.6f,
            cy + _pose.right.y * kScale, kScale, _open, background);
}
