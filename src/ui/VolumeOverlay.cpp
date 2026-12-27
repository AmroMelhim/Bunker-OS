#include "ui/VolumeOverlay.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "ui/Ui.h"

void VolumeOverlay::open(int step)
{
    _open = true;
    _touchedAt = millis();
    if (step != 0) {
        change(step);
    }
}

void VolumeOverlay::change(int step)
{
    Settings values = os().settings.get();
    values.volume = constrain(values.volume + step * config::kVolumeStep, 0, 100);
    values.muted = false;
    os().applySettings(values);
    // Always audible, even with UI sounds off, so the new level can be judged.
    os().audio.playTone(Tone::Adjust);
}

void VolumeOverlay::onInput(InputEvent event)
{
    _touchedAt = millis();
    Settings values = os().settings.get();
    switch (event) {
        case InputEvent::EncoderLeft:
            change(-1);
            break;
        case InputEvent::EncoderRight:
            change(1);
            break;
        case InputEvent::ConfirmPressed:
            _open = false;
            os().sound(Tone::Select);
            break;
        case InputEvent::BackPressed:
            values.muted = !values.muted;
            os().applySettings(values);
            os().sound(Tone::Select);  // Heard only when the sound comes back
            break;
        default:
            break;
    }
}

bool VolumeOverlay::update(uint32_t now)
{
    if (_open && now - _touchedAt >= config::kVolumeOverlayMs &&
        !os().input.isDown(Control::Encoder)) {
        _open = false;
        return true;
    }
    return false;
}

void VolumeOverlay::render(Canvas& c)
{
    using namespace theme;
    const Settings& values = os().settings.get();
    constexpr int kX = 70;
    constexpr int kW = 180;
    c.fillRect(kX, 3, kW, 32, kBackground);
    c.drawRect(kX, 3, kW, 32, values.muted ? kTextMuted : kOrange);
    char label[8];
    snprintf(label, sizeof(label), "%d%%", values.volume);
    ui::text(c, values.muted ? "MUTED" : label, kX + kW / 2, 18, ui::Font::Small, kText,
             ui::Align::Centre);
    ui::segmentedBar(c, kX + 8, 22, kW - 14, 8, values.volume, 20,
                     values.muted ? kTextMuted : kOrange);
}
