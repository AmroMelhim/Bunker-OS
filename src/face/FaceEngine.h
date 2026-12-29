// The robot's face. One engine holds one animated pose; every view (full screen, embedded in an
// app, or the tiny eyes in the top bar) draws that same pose at its own size.
#pragma once

#include "face/Expression.h"
#include "hardware/DisplayManager.h"

// What the robot is doing right now. The engine turns this into an expression, so screens and
// services never set the face directly.
struct FaceInputs {
    bool listening = false;
    bool speaking = false;
    bool thinking = false;
    Expression mood = Expression::Count;  // What fits the open screen. Count leaves it to the robot
    bool lowBattery = false;
    bool maySleep = false;
    int levelPercent = 0;       // Microphone or speaker level
    uint32_t sleepAfterMs = 0;  // 0 never sleeps
    bool idleMotion = true;     // Glances, yawns and other random movement
    bool antics = false;        // Silly faces now and then, while the robot waits
};

class FaceEngine {
public:
    void begin(uint32_t now);  // Starts with closed eyes that open
    void update(uint32_t now, const FaceInputs& inputs);
    void noteActivity(uint32_t now);  // Any user input; wakes a sleeping face

    // A short reaction, such as Happy after a success. Listening, thinking and speaking win.
    void react(Expression expression, uint32_t durationMs);
    // Shows one expression until cleared with Expression::Count. For the face test.
    void force(Expression expression) { _forced = expression; }

    Expression expression() const { return _expression; }
    bool moving() const { return _moving; }  // The picture changed since the last update

    // (cx, cy) is the point between the eyes. At scale 1 the face is about 170 x 110 pixels.
    void draw(Canvas& c, int cx, int cy, float scale, uint16_t background) const;
    void drawMini(Canvas& c, int cx, int cy, uint16_t background) const;

private:
    struct Eye {
        float x, y;     // Offset from the eye's normal place
        float w, h, r;  // Size and corner radius
        float tilt;     // Rotation in radians
        float lid;      // Upper lid, 0 open to 1 closed
        float slant;    // Lid angle: positive lowers the inner side (angry), negative the outer
        float smile;    // Lower lid pushed up into an arc, 0 to 1
        float cross;    // Morph into an X, 0 to 1
    };
    struct Pose {
        Eye left, right;
        float mouth;       // Visibility, 0 to 1
        float mouthWidth;  // 1 is the normal width
        float mouthOpen;   // Extra height in the middle, in pixels
        float mouthCurve;  // Positive smiles, negative frowns
        float mouthWave;   // Zigzag, in pixels
    };

    Expression choose(uint32_t now, const FaceInputs& inputs);
    Pose target(uint32_t now, const FaceInputs& inputs);
    void updateIdle(uint32_t now, bool motion);
    void updateAntics(uint32_t now, bool allowed);
    static void drawEye(Canvas& c, const Eye& eye, float inner, float cx, float cy, float scale,
                        float open, uint16_t background);

    Pose _pose = {};
    Expression _expression = Expression::Waking;
    Expression _forced = Expression::Count;
    Expression _reaction = Expression::Count;
    uint32_t _reactionUntil = 0;
    uint32_t _expressionSince = 0;
    uint32_t _activityAt = 0;
    uint32_t _wakingUntil = 0;
    uint32_t _now = 0;
    float _level = 0.0f;
    float _open = 0.0f;  // Blink, 0 closed to 1 open
    float _gazeX = 0.0f;
    float _gazeY = 0.0f;
    uint32_t _nextBlinkAt = 0;
    uint32_t _nextGazeAt = 0;
    uint32_t _nextYawnAt = 0;
    uint32_t _yawnUntil = 0;
    Expression _antic = Expression::Count;
    Expression _lastAntic = Expression::Count;
    uint32_t _anticAt = 0;  // When the next one starts, or the current one ends
    bool _moving = true;
};
