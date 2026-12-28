// The song on the speaker, its controls and its lyrics.
#pragma once

#include <memory>
#include <vector>

#include "core/Screen.h"
#include "services/Lyrics.h"

class MusicScreen : public Screen {
public:
    void onEnter() override;
    void onExit() override;
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;

private:
    enum Button { kPrevious, kPlay, kNext, kButtonCount };
    struct Row {
        const char* text;
        uint8_t length;
    };

    bool plainLyrics() const;
    int visibleRows() const;
    void wrap(Canvas& c);
    void press();
    void renderLyrics(Canvas& c);
    void renderSynced(Canvas& c);
    void renderPlain(Canvas& c);
    void renderButtons(Canvas& c);

    int _button = kPlay;
    bool _scrolling = false;  // Plain lyrics only: the knob scrolls instead of choosing a button
    int _firstRow = 0;
    // Plain lyrics broken into rows. _wrapped keeps their text alive.
    std::shared_ptr<const Lyrics> _wrapped;
    std::vector<Row> _rows;
    uint32_t _drawnAt = 0;
};
