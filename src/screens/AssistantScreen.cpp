#include "screens/AssistantScreen.h"

#include "core/System.h"
#include "ui/Ui.h"

using namespace theme;

bool AssistantScreen::onInput(InputEvent event)
{
    if (event != InputEvent::ActionPressed) {
        return false;
    }
    if (os().screens.voice().canReplay()) {
        os().screens.voice().replay();
    } else {
        os().sound(Tone::Error);
        os().screens.toast("NO REPLY YET");
    }
    return true;
}

void AssistantScreen::render(Canvas& c)
{
    os().face.draw(c, 64, 58, 0.56f, kBackground);
    ui::text(c, "HOLD ORANGE", 134, 54, ui::Font::Title, kText);
    ui::text(c, "THEN TALK TO ME", 134, 78, ui::Font::Body, kOrange);
    c.fillRect(12, 110, 296, 2, kBorder);
    const AssistantError problem = os().assistant.unavailable();
    const AssistantReply& reply = os().assistant.reply();
    if (problem != AssistantError::None) {
        ui::text(c, assistantErrorText(problem), 160, 134, ui::Font::Body, kRed,
                 ui::Align::Centre);
        ui::text(c, "See Settings > Network.", 160, 154, ui::Font::Small, kTextDim,
                 ui::Align::Centre);
    } else if (reply.question[0] != '\0') {
        ui::text(c, "You asked:", 160, 132, ui::Font::Small, kTextMuted, ui::Align::Centre);
        ui::text(c, reply.question, 160, 152, ui::Font::Small, kTextDim, ui::Align::Centre, 300);
    } else {
        ui::text(c, "Ask me anything, for up to 10 seconds.", 160, 142, ui::Font::Small, kTextDim,
                 ui::Align::Centre);
    }
}
