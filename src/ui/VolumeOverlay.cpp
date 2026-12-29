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
            _open = false;
            os().sound(Tone::Back);
            break;
        case InputEvent::ActionPressed:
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
    constexpr int kH = 18;
    ui::box(c, kX, 3, kW, kH, kBackground, values.muted ? kTextMuted : kOrange);
    ui::volumeBar(c, kX + 5, 8, kW - 8, kH - 10);
}
