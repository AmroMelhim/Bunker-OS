// The song on the speaker. The face or the lyrics have the whole screen; the song's name and the
// controls come over them when the knob is touched, and leave again.
#pragma once

#include <memory>
#include <vector>

#include "core/Screen.h"
#include "services/Lyrics.h"

class MusicScreen : public Screen {
public:
    void onEnter() override;
    void onResume() override { onEnter(); }
    void onExit() override;
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;
    bool animated() const override;
    Expression face() const override;

private:
    enum Button { kPrevious, kPlay, kNext, kLyrics, kVolume, kButtonCount };
    struct Row {
        const char* text;
        uint8_t length;
    };

    bool plainLyrics() const;
    void wrap(Canvas& c);
    void touch();
    void press();
    void turnVolume(int step);
    void sendVolume();
    int shownVolume() const;

    void renderFace(Canvas& c, const char* message);
    bool renderLyrics(Canvas& c);  // False when there are none to show
    void renderSynced(Canvas& c);
    void renderPlain(Canvas& c);
    void renderControls(Canvas& c);

    int _button = kPlay;
    bool _controls = false;
    uint32_t _shownAt = 0;    // When the controls came
    uint32_t _touchedAt = 0;  // The last use of the knob

    bool _volumeOpen = false;
    int _volume = -1;  // Chosen but not sent yet, or -1
    uint32_t _volumeAt = 0;

    bool _scrolling = false;  // Plain lyrics only: the knob scrolls them
    int _firstRow = 0;
    // Plain lyrics broken into rows. _wrapped keeps their text alive.
    std::shared_ptr<const Lyrics> _wrapped;
    std::vector<Row> _rows;

    int _line = -1;  // Synced lyrics: the current line, and when it began
    uint32_t _lineAt = 0;
    uint32_t _drawnAt = 0;
};
