// Quadrature decoding for the EC11. No hardware access, so it runs in host tests.
#pragma once

// One step is a full low pulse on A during which B changed. B at the falling edge gives the
// direction. Contact bounce on A leaves B unchanged, so it can never count as a step.
// Only A defines the step because an EC11's B contact may switch right at the detent.
class EncoderDecoder {
public:
    void reset(bool a, bool b)
    {
        _a = a;
        _bAtFall = b;
        _armed = false;
    }

    // Returns +1 for right, -1 for left, 0 for no step.
    inline __attribute__((always_inline)) int update(bool a, bool b)
    {
        if (a == _a) {
            return 0;
        }
        _a = a;
        if (!a) {
            _bAtFall = b;
            _armed = true;
            return 0;
        }
        if (!_armed || b == _bAtFall) {
            return 0;
        }
        _armed = false;
        return _bAtFall ? 1 : -1;
    }

private:
    bool _a = true;
    bool _bAtFall = true;
    bool _armed = false;
};
