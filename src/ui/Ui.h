// Shared drawing components. Every screen builds on these so spacing, colours and type match.
#pragma once

#include "hardware/DisplayManager.h"
#include "ui/Theme.h"

namespace ui {

enum class Font : uint8_t { Small, Body, Title, Huge, Clock };  // Clock has only digits and colons
enum class Align : uint8_t { Left, Centre, Right };
enum class Icon : uint8_t {
    Assistant, Home, Music, Notes, Calendar, Weather, Focus, Server, Tasks, Bell, Settings
};

// y is the text baseline. Text wider than maxWidth is cut and ends in "..".
void text(Canvas& c, const char* value, int x, int y, Font font, uint16_t colour,
          Align align = Align::Left, int maxWidth = 0);
int textWidth(Canvas& c, const char* value, Font font);

enum class Key : uint8_t { Red, Knob, Green };

// A key marker with its label. Returns the x position after the label.
int keyHint(Canvas& c, int x, int baseline, Key key, const char* label);
// Battery symbol in the top-right corner, with a bolt while USB is connected.
void battery(Canvas& c);
// Wi-Fi symbol next to it: grey when connected, red without Wi-Fi or server. Not drawn before
// the network is set up.
void wifi(Canvas& c);
// Centred lines broken at spaces. y is the first baseline.
void wrappedText(Canvas& c, const char* value, int cx, int y, int width, int lineHeight,
                 int maxLines, Font font, uint16_t colour);
// The same for longer text, in pages. progress from 0 to 1 picks the page.
void pagedText(Canvas& c, const char* value, int cx, int y, int width, int lineHeight,
               int linesPerPage, Font font, uint16_t colour, float progress);
// Minutes and seconds, for example 1:07.
void formatTime(char* out, size_t size, uint32_t samples);
// Tiny live eyes, the title, Wi-Fi and the battery.
void statusBar(Canvas& c, const char* title);
// Any hint may be nullptr. Left is the red button, centre the knob, right the green button.
void footer(Canvas& c, const char* red, const char* knob, const char* green);

void panel(Canvas& c, int x, int y, int w, int h, bool selected = false);
void segmentedBar(Canvas& c, int x, int y, int w, int h, int percent, int segments,
                  uint16_t colour = theme::kOrange);
// The speaker volume, grey while muted.
void volumeBar(Canvas& c, int x, int y, int w, int h);
// A circle of 60 segments, lit between two points given as 0 to 1, clockwise from the top.
void ring(Canvas& c, int cx, int cy, int radius, int thickness, float from, float to,
          uint16_t colour);
void toggle(Canvas& c, int x, int y, bool on);
// A round slider that is open at the bottom, with a knob at position 0 to 1. steps is the number
// of values it can have.
void dial(Canvas& c, int cx, int cy, int radius, int thickness, float position, int steps,
          uint16_t colour, uint16_t knob);
enum class Playback : uint8_t { Previous, Play, Pause, Next };
void playbackIcon(Canvas& c, Playback icon, int cx, int cy, uint16_t colour);
// A whole screen saying why there is nothing to show, below the status bar.
void notice(Canvas& c, const char* headline, const char* detail);
// Fits a 30 x 30 pixel box at scale 1.
void icon(Canvas& c, Icon icon, int cx, int cy, float scale, uint16_t colour, uint16_t background);

// Selection and scrolling for a vertical list. drawRow gets the row's rectangle.
class ListState {
public:
    bool move(int step, int count);
    int selected() const { return _selected; }
    int firstVisible(int visibleRows);

private:
    int _selected = 0;
    int _first = 0;
};

constexpr int kRowHeight = 25;
constexpr int kVisibleRows = 5;
int rowTop(int visibleIndex);
void listRow(Canvas& c, int visibleIndex, bool selected, const char* label, const char* value,
             uint16_t valueColour = theme::kOrange);
void scrollBar(Canvas& c, int first, int count);

}  // namespace ui
