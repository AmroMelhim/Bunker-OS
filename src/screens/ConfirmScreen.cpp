#include "screens/ConfirmScreen.h"

#include "core/System.h"
#include "ui/Ui.h"

using namespace theme;

bool ConfirmScreen::onInput(InputEvent event)
{
    if (event != InputEvent::ConfirmPressed) {
        return false;
    }
    os().screens.pop();
    _onConfirm();
    return true;
}

void ConfirmScreen::render(Canvas& c)
{
    ui::statusBar(c, "CONFIRM");
    ui::panel(c, 20, 40, 280, 90, true);
    ui::text(c, _question, 160, 80, ui::Font::Title, kText, ui::Align::Centre);
    ui::text(c, _detail, 160, 108, ui::Font::Small, kTextDim, ui::Align::Centre);
    ui::footer(c, "CANCEL", "YES", nullptr);
}
