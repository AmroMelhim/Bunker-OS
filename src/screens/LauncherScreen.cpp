#include "screens/LauncherScreen.h"

#include "core/System.h"
#include "screens/PlannedAppScreen.h"
#include "ui/Ui.h"

using namespace theme;

namespace {
constexpr int kColumns = 3;
constexpr int kPerPage = 6;
constexpr int kTileWidth = 103;
constexpr int kTileHeight = 71;
int lastSelected = 0;  // Kept while the launcher is closed
}  // namespace

void LauncherScreen::onEnter() { _selected = lastSelected; }

bool LauncherScreen::onInput(InputEvent event)
{
    const int count = os().apps.count();
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            _selected = (_selected + (event == InputEvent::EncoderRight ? 1 : count - 1)) % count;
            lastSelected = _selected;
            os().sound(Tone::Move);
            return true;
        case InputEvent::ConfirmPressed: {
            const AppInfo& app = os().apps.at(_selected);
            os().sound(Tone::Select);
            os().screens.push(app.available()
                                  ? app.create()
                                  : std::unique_ptr<Screen>(new PlannedAppScreen(app)));
            return true;
        }
        default:
            return false;
    }
}

void LauncherScreen::render(Canvas& c)
{
    const AppRegistry& apps = os().apps;
    const int page = _selected / kPerPage;

    // The key hints share the top line, so the tiles get the rest of the screen.
    const int x = ui::keyHint(c, 6, 16, ui::Key::Red, "HOME");
    ui::keyHint(c, x + 12, 16, ui::Key::Knob, "OPEN");
    os().face.drawMini(c, 160, 11, kBackground);
    ui::wifi(c);
    ui::battery(c);

    for (int i = 0; i < kPerPage; ++i) {
        const int index = page * kPerPage + i;
        if (index >= apps.count()) {
            break;
        }
        const AppInfo& app = apps.at(index);
        const bool selected = index == _selected;
        const int left = 2 + (i % kColumns) * (kTileWidth + 3);
        const int top = 23 + (i / kColumns) * (kTileHeight + 3);
        ui::panel(c, left, top, kTileWidth, kTileHeight, selected);
        ui::icon(c, app.icon, left + kTileWidth / 2, top + 28, 1.4f,
                 app.available() || selected ? kOrange : kTextMuted,
                 selected ? kSelection : kPanel);
        ui::text(c, app.name, left + kTileWidth / 2, top + 63, ui::Font::Small,
                 selected ? kText : kTextDim, ui::Align::Centre, kTileWidth - 6);
    }
}
