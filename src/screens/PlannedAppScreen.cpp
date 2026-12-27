#include "screens/PlannedAppScreen.h"

#include "core/System.h"

using namespace theme;

void PlannedAppScreen::onEnter() { os().face.react(Expression::Confused, 3000); }

void PlannedAppScreen::render(Canvas& c)
{
    ui::statusBar(c, _app.name);
    os().face.draw(c, 60, 62, 0.52f, kBackground);
    ui::text(c, "NOT BUILT YET", 128, 58, ui::Font::Title, kText);
    char phase[24];
    snprintf(phase, sizeof(phase), "PLANNED: PHASE %d", _app.plannedPhase);
    ui::text(c, phase, 128, 82, ui::Font::Body, kOrange);
    ui::text(c, _app.summary, 160, 122, ui::Font::Small, kTextDim, ui::Align::Centre);
    ui::footer(c, "BACK", nullptr, nullptr);
}
