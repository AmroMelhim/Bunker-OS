// Keeps a face on the screen for a while, then picks another one from a weighted list.
// No hardware access, so it runs in host tests. The caller brings the random numbers.
#pragma once

#include "face/Expression.h"

struct Mood {
    Expression face;
    uint8_t weight;  // How often it comes up, compared to the others
};

// The mood for a roll from 0 to the sum of the weights. Avoids "before" when there is a choice.
inline Expression pickMood(const Mood* moods, int count, uint32_t roll, Expression before)
{
    uint32_t total = 0;
    for (int pass = 0; pass < 2 && total == 0; ++pass) {
        if (pass == 1) {
            before = Expression::Count;  // It is the only one
        }
        for (int i = 0; i < count; ++i) {
            total += moods[i].face == before ? 0 : moods[i].weight;
        }
    }
    if (total == 0) {
        return Expression::Idle;
    }
    roll %= total;
    for (int i = 0; i < count; ++i) {
        const uint32_t weight = moods[i].face == before ? 0 : moods[i].weight;
        if (roll < weight) {
            return moods[i].face;
        }
        roll -= weight;
    }
    return Expression::Idle;
}

class MoodCycle {
public:
    // key names the list. A new key changes the face at once.
    Expression at(uint32_t now, const Mood* moods, int count, uint32_t key, uint32_t random)
    {
        if (!_started || key != _key || static_cast<int32_t>(now - _until) >= 0) {
            _started = true;
            _key = key;
            _face = pickMood(moods, count, random / 3000, _face);
            // A face is never picked twice in a row, so the common ones also stay longer.
            uint32_t weight = 0;
            for (int i = 0; i < count; ++i) {
                weight = moods[i].face == _face ? moods[i].weight : weight;
            }
            _until = now + 3000 + weight * 1500 + random % 3000;
        }
        return _face;
    }
    void skip() { _started = false; }

private:
    Expression _face = Expression::Count;
    uint32_t _until = 0;
    uint32_t _key = 0;
    bool _started = false;
};
