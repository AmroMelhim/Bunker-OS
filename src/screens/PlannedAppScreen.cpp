#include "screens/PlannedAppScreen.h"

#include "core/System.h"

using namespace theme;

void PlannedAppScreen::render(Canvas& c)
{
    os().face.draw(c, 160, 58, 0.8f, kBackground);
    ui::text(c, _app.name, 160, 126, ui::Font::Title, kOrange, ui::Align::Centre);
    char text[64];
    snprintf(text, sizeof(text), "Not built yet. %s", _app.summary);
    ui::text(c, text, 160, 148, ui::Font::Small, kTextDim, ui::Align::Centre, 312);
}
