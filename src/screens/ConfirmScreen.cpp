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
    os().face.draw(c, 160, 48, 0.62f, kBackground);
    ui::text(c, _question, 160, 118, ui::Font::Title, kOrange, ui::Align::Centre);
    ui::text(c, _detail, 160, 144, ui::Font::Small, kText, ui::Align::Centre);
}
