#include "screens/AssistantScreen.h"

#include "core/System.h"
#include "ui/Ui.h"

using namespace theme;

namespace {
using Outcome = MockAssistantService::Outcome;
const char* const kOutcomes[] = {"NORMAL", "ERROR", "NO ANSWER"};
}  // namespace

bool AssistantScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight: {
            constexpr int kCount = static_cast<int>(Outcome::Count);
            const int step = event == InputEvent::EncoderRight ? 1 : kCount - 1;
            os().assistant.setOutcome(static_cast<Outcome>(
                (static_cast<int>(os().assistant.outcome()) + step) % kCount));
            os().sound(Tone::Move);
            return true;
        }
        case InputEvent::ActionPressed:
            if (os().screens.voice().canReplay()) {
                os().screens.voice().replay();
            } else {
                os().sound(Tone::Error);
                os().screens.toast("NO REPLY YET");
            }
            return true;
        default:
            return false;
    }
}

void AssistantScreen::render(Canvas& c)
{
    ui::statusBar(c, "ASSISTANT");
    os().face.draw(c, 60, 58, 0.52f, kBackground);
    ui::text(c, "HOLD ORANGE", 128, 54, ui::Font::Title, kText);
    ui::text(c, "THEN TALK TO ME", 128, 78, ui::Font::Body, kOrange);
    c.drawFastHLine(12, 100, 296, kBorder);
    ui::text(c, "Simulated: no server is connected yet.", 160, 118, ui::Font::Small, kTextDim,
             ui::Align::Centre);
    char label[32];
    snprintf(label, sizeof(label), "< %s >",
             kOutcomes[static_cast<int>(os().assistant.outcome())]);
    ui::text(c, "Test reply", 60, 138, ui::Font::Small, kTextMuted);
    ui::text(c, label, 260, 138, ui::Font::Small, kOrange, ui::Align::Right);
    ui::footer(c, "BACK", nullptr, "REPLAY");
}
