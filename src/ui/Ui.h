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

// Battery symbol in the top-right corner, with a bolt while USB is connected.
void battery(Canvas& c);
// Wi-Fi symbol next to it: orange when connected, red without Wi-Fi or server. Not drawn before
// the network is set up.
void wifi(Canvas& c);
void wifiSymbol(Canvas& c, int x, int y, float scale, uint16_t colour);  // (x, y) is its dot
// Centred lines broken at spaces. y is the first baseline.
void wrappedText(Canvas& c, const char* value, int cx, int y, int width, int lineHeight,
                 int maxLines, Font font, uint16_t colour);
// The same for longer text, in pages. progress from 0 to 1 picks the page.
void pagedText(Canvas& c, const char* value, int cx, int y, int width, int lineHeight,
               int linesPerPage, Font font, uint16_t colour, float progress);
int lineCount(Canvas& c, const char* value, int width, Font font);  // Of wrappedText
// Minutes and seconds, for example 1:07.
void formatTime(char* out, size_t size, uint32_t samples);
// Tiny live eyes, the title, Wi-Fi and the battery. Only the menu and the settings have it.
void statusBar(Canvas& c, const char* title);

// A filled box with stepped corners, as in old games.
void box(Canvas& c, int x, int y, int w, int h, uint16_t fill, uint16_t border);
void panel(Canvas& c, int x, int y, int w, int h, bool selected = false);
// Corner marks around a box that move in and out. Shows what the knob has selected.
void brackets(Canvas& c, int x, int y, int w, int h, uint16_t colour = theme::kText);
void segmentedBar(Canvas& c, int x, int y, int w, int h, int percent, int segments,
                  uint16_t colour = theme::kOrange);
// The speaker volume, grey while muted.
void volumeBar(Canvas& c, int x, int y, int w, int h);
// A circle of 60 segments, lit between two points given as 0 to 1, clockwise from the top.
void ring(Canvas& c, int cx, int cy, int radius, int thickness, float from, float to,
          uint16_t colour);
// inverted is for an orange background.
void toggle(Canvas& c, int x, int y, bool on, bool inverted = false);
// A round slider that is open at the bottom, with a knob at position 0 to 1. steps is the number
// of values it can have.
void dial(Canvas& c, int cx, int cy, int radius, int thickness, float position, int steps,
          uint16_t colour, uint16_t knob);
enum class Playback : uint8_t { Previous, Play, Pause, Next, Lyrics, Volume };
void playbackIcon(Canvas& c, Playback icon, int cx, int cy, uint16_t colour);
// A whole screen saying why there is nothing to show.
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

// Where a list goes. Those in the settings leave room for the status bar.
struct ListArea {
    int top;
    int rowHeight;
    int rows;

    int rowTop(int visibleIndex) const { return top + visibleIndex * rowHeight; }
};
constexpr ListArea kBarList = {theme::kBarHeight + 2, 29, 5};
constexpr ListArea kFullList = {2, 28, 6};
void listRow(Canvas& c, const ListArea& area, int visibleIndex, bool selected, const char* label,
             const char* value, uint16_t valueColour = theme::kOrange);
void scrollBar(Canvas& c, const ListArea& area, int first, int count);

}  // namespace ui
