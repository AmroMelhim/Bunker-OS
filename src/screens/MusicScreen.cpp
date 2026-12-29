#include "screens/MusicScreen.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "face/Moods.h"
#include "screens/DeviceNotice.h"

using namespace theme;

namespace {

constexpr int kRowHeight = 23;
constexpr int kRows = 7;  // Of plain lyrics
constexpr int kTextWidth = 304;
constexpr int kBarTop = 128;           // Of the controls
constexpr uint32_t kSlideMs = 160;     // The controls move in, and so does a new line
constexpr uint32_t kRedrawMs = 100;    // While playing, for the lyrics

const MediaState& media() { return os().devices.media(); }
bool ready() { return os().devices.mediaKnown() && os().network.status().wifi; }
// Some sources, such as radio, play without a title.
bool hasSong() { return media().song != 0 || media().playing; }
bool lyricsOn() { return os().settings.get().lyrics; }

}  // namespace

void MusicScreen::onEnter()
{
    os().devices.watch(DeviceService::Watch::Media);
    touch();
}

void MusicScreen::onExit()
{
    sendVolume();
    os().devices.watch(DeviceService::Watch::Nothing);
}

Expression MusicScreen::face() const
{
    return ready() && media().playing ? moods::music() : Expression::Count;
}

bool MusicScreen::plainLyrics() const
{
    const std::shared_ptr<const Lyrics>& lyrics = os().devices.lyrics();
    return lyricsOn() && lyrics != nullptr && lyrics->readable && !lyrics->synced;
}

void MusicScreen::touch()
{
    _touchedAt = millis();
    if (!_controls) {
        _controls = true;
        _shownAt = _touchedAt;
    }
}

// ---- Input ----

int MusicScreen::shownVolume() const { return _volume >= 0 ? _volume : media().volume; }

void MusicScreen::turnVolume(int step)
{
    // The server can't say how loud the speaker is, so an unknown volume starts low.
    const int from = shownVolume() >= 0 ? shownVolume() : config::kMusicVolumeGuess;
    _volume = constrain(from + step * config::kMusicVolumeStep, 0, 100);
    _volumeAt = millis();
}

void MusicScreen::sendVolume()
{
    if (_volume < 0) {
        return;
    }
    DeviceCommand command;
    command.kind = DeviceCommand::Kind::Volume;
    command.volume = _volume;
    if (os().devices.send(command)) {
        _volume = -1;
    } else {
        _volumeAt = millis();  // Too many commands are waiting, so try again
    }
}

void MusicScreen::press()
{
    if (_button == kVolume) {
        _volumeOpen = true;
        os().sound(Tone::Select);
        return;
    }
    if (_button == kLyrics) {
        Settings values = os().settings.get();
        values.lyrics = !values.lyrics;
        os().applySettings(values);
        os().sound(Tone::Select);
        return;
    }
    DeviceCommand command;
    command.kind = _button == kPlay   ? DeviceCommand::Kind::Playback
                   : _button == kNext ? DeviceCommand::Kind::Next
                                      : DeviceCommand::Kind::Previous;
    command.on = !media().playing;
    sendToDevices(command);
}

bool MusicScreen::onInput(InputEvent event)
{
    if (!ready()) {
        if (event == InputEvent::ActionPressed) {
            retryDevices();
            return true;
        }
        return false;
    }
    if (!hasSong()) {
        return false;
    }
    const bool turn = event == InputEvent::EncoderLeft || event == InputEvent::EncoderRight;
    const int step = event == InputEvent::EncoderRight ? 1 : -1;

    if (_scrolling) {
        if (turn) {
            const int last = max(static_cast<int>(_rows.size()) - kRows, 0);
            const int next = constrain(_firstRow + step, 0, last);
            if (next != _firstRow) {
                _firstRow = next;
                os().sound(Tone::Move);
            }
            return true;
        }
        if (event == InputEvent::BackPressed || event == InputEvent::ActionPressed ||
            event == InputEvent::ConfirmPressed) {
            _scrolling = false;  // Follows the song again
            os().sound(Tone::Back);
            return true;
        }
        return false;
    }
    if (event == InputEvent::ActionPressed) {
        if (plainLyrics()) {
            _scrolling = true;
            _controls = _volumeOpen = false;
            os().sound(Tone::Select);
        }
        return true;
    }
    if (_volumeOpen && _controls) {
        if (turn) {
            touch();
            turnVolume(step);
            return true;
        }
        if (event == InputEvent::ConfirmPressed || event == InputEvent::BackPressed) {
            touch();
            _volumeOpen = false;
            os().sound(event == InputEvent::BackPressed ? Tone::Back : Tone::Select);
            return true;
        }
        return false;
    }
    if (!turn && event != InputEvent::ConfirmPressed) {
        return false;
    }
    if (!_controls) {
        touch();  // The first touch only brings the controls back
        os().sound(Tone::Move);
        return true;
    }
    touch();
    if (event == InputEvent::ConfirmPressed) {
        press();
        return true;
    }
    const int next = constrain(_button + step, 0, kButtonCount - 1);
    if (next != _button) {
        _button = next;
        os().sound(Tone::Move);
    }
    return true;
}

void MusicScreen::update(uint32_t now)
{
    if (_controls && now - _touchedAt >= config::kMusicControlsMs) {
        _controls = _volumeOpen = false;
        os().screens.invalidate();
    }
    if (_volume >= 0 && now - _volumeAt >= config::kMusicVolumeSendMs) {
        sendVolume();
    }
    if (media().playing && now - _drawnAt >= kRedrawMs) {
        os().screens.invalidate();
    }
}

bool MusicScreen::animated() const
{
    const uint32_t now = millis();
    return _controls || now - _lineAt < kSlideMs * 2;
}

// ---- Drawing ----

// The font has one width for every letter, so rows are counted in letters.
void MusicScreen::wrap(Canvas& c)
{
    const std::shared_ptr<const Lyrics>& lyrics = os().devices.lyrics();
    if (!plainLyrics()) {
        _scrolling = false;
    }
    if (_wrapped == lyrics) {
        return;
    }
    _wrapped = lyrics;
    _rows.clear();
    _firstRow = 0;
    _line = -1;
    if (lyrics == nullptr || !lyrics->readable || lyrics->synced) {
        std::vector<Row>().swap(_rows);
        return;
    }
    const size_t most = kTextWidth / ui::textWidth(c, "M", ui::Font::Body);
    for (int i = 0; i < lyrics->count(); ++i) {
        const char* text = lyrics->line(i).text;
        do {
            size_t length = strlen(text);
            if (length > most) {
                length = most;
                while (length > 0 && text[length] != ' ') {
                    --length;
                }
                length = length == 0 ? most : length;
            }
            _rows.push_back({text, static_cast<uint8_t>(length)});
            text += length;
            text += *text == ' ' ? 1 : 0;
        } while (*text != '\0');
    }
}

void MusicScreen::render(Canvas& c)
{
    _drawnAt = millis();
    if (deviceNotice(c, os().devices.mediaKnown(), true)) {
        return;
    }
    if (!hasSong()) {
        ui::notice(c, "NOTHING PLAYING", "Start a song on your speaker, or ask me to play one.");
        return;
    }
    wrap(c);
    if (!lyricsOn()) {
        renderFace(c, nullptr);
    } else if (!renderLyrics(c)) {
        const LyricsState state = os().devices.lyricsState();
        renderFace(c, state == LyricsState::Loading   ? "Looking for lyrics..."
                      : state == LyricsState::Missing ? "No lyrics for this song"
                      : state == LyricsState::Ready   ? "These lyrics use letters I can't show"
                                                      : "Lyrics not available now");
    }
    if (_controls) {
        renderControls(c);
    }
}

// The whole face, with one small line below it
void MusicScreen::renderFace(Canvas& c, const char* message)
{
    os().face.draw(c, 160, 78, 0.94f, kBackground);
    if (message != nullptr) {
        ui::text(c, message, 160, 162, ui::Font::Small, kTextDim, ui::Align::Centre);
    } else {
        ui::text(c, media().title, 160, 162, ui::Font::Small, kTextDim, ui::Align::Centre, 300);
    }
}

bool MusicScreen::renderLyrics(Canvas& c)
{
    const std::shared_ptr<const Lyrics>& lyrics = os().devices.lyrics();
    if (os().devices.lyricsState() != LyricsState::Ready || lyrics == nullptr || !lyrics->readable) {
        return false;
    }
    if (lyrics->synced) {
        renderSynced(c);
    } else {
        renderPlain(c);
    }
    return true;
}

void MusicScreen::renderSynced(Canvas& c)
{
    const Lyrics& lyrics = *os().devices.lyrics();
    // Raising the offset makes the song seem further along, so the lines come earlier.
    const float position =
        media().positionAt(DeviceService::clock()) + config::kLyricsOffsetMs / 1000.0f;
    const int current = isnan(position) ? -1 : lyrics.at(position);
    const int count = lyrics.count();
    if (current != _line) {
        _line = current;
        _lineAt = millis();
    }
    const uint32_t passed = millis() - _lineAt;
    const int rise = passed >= kSlideMs ? 0 : 12 - static_cast<int>(12 * passed / kSlideMs);

    if (current > 0) {
        ui::text(c, lyrics.line(current - 1).text, 160, 24 + rise, ui::Font::Small, kTextMuted,
                 ui::Align::Centre, kTextWidth);
    }
    const char* text = current >= 0 ? lyrics.line(current).text : "";
    if (text[0] == '\0') {
        // A pause: three blocks take turns
        const int lit = millis() / 300 % 3;
        for (int i = 0; i < 3; ++i) {
            c.fillRect(130 + i * 24, i == lit ? 74 : 80, 12, 12, i == lit ? kOrange : kSelection);
        }
    } else {
        // Large if it fits in three rows, else smaller, in pages that turn while it is sung
        constexpr int kLargest = 3;
        const int large = ui::lineCount(c, text, kTextWidth, ui::Font::Title);
        const bool fits = large <= kLargest;
        const ui::Font font = fits ? ui::Font::Title : ui::Font::Body;
        const int height = fits ? 26 : 21;
        const int most = fits ? kLargest : 4;
        const int rows = fits ? large : min(ui::lineCount(c, text, kTextWidth, font), most);
        float progress = 0.0f;
        if (current + 1 < count) {
            const float start = lyrics.line(current).time;
            const float length = lyrics.line(current + 1).time - start;
            progress = length > 0.0f ? (position - start) / length : 0.0f;
        }
        ui::pagedText(c, text, 160, 91 - (rows - 1) * height / 2 + rise, kTextWidth, height, most,
                      font, kOrange, progress);
    }
    if (current + 1 < count) {
        ui::text(c, lyrics.line(current + 1).text, 160, 156 + rise, ui::Font::Small, kTextDim,
                 ui::Align::Centre, kTextWidth);
    }
}

// Without times, the text moves along with the song as a whole. Green lets the knob scroll it.
void MusicScreen::renderPlain(Canvas& c)
{
    const int count = _rows.size();
    const int last = max(count - kRows, 0);
    const float position = media().positionAt(DeviceService::clock());
    const float duration = media().duration;
    if (!_scrolling && !isnan(position) && !isnan(duration) && duration > 0.0f) {
        _firstRow = lroundf(constrain(position / duration, 0.0f, 1.0f) * last);
    }
    _firstRow = constrain(_firstRow, 0, last);
    char text[64];
    for (int i = 0; i < kRows && _firstRow + i < count; ++i) {
        const Row& row = _rows[_firstRow + i];
        const size_t length = min<size_t>(row.length, sizeof(text) - 1);
        memcpy(text, row.text, length);
        text[length] = '\0';
        ui::text(c, text, 6, 18 + i * kRowHeight, ui::Font::Body, _scrolling ? kText : kOrange);
    }
    if (last > 0 && _scrolling) {
        const int bar = max(kHeight * kRows / count, 10);
        c.fillRect(kWidth - 4, 0, 4, kHeight, kPanelAlt);
        c.fillRect(kWidth - 4, (kHeight - bar) * _firstRow / last, 4, bar, kOrange);
    }
}

void MusicScreen::renderControls(Canvas& c)
{
    const MediaState& song = media();
    const uint32_t passed = millis() - _shownAt;
    const int away = passed >= kSlideMs ? 0 : 42 - static_cast<int>(42 * passed / kSlideMs);

    c.fillRect(0, 0, kWidth, 40 - away, kBackground);
    if (away < 36) {
        ui::text(c, song.title[0] != '\0' ? song.title : "UNKNOWN SONG", 160, 18 - away,
                 ui::Font::Body, kText, ui::Align::Centre, 308);
        ui::text(c, song.artist, 160, 34 - away, ui::Font::Small, kTextDim, ui::Align::Centre, 308);
    }

    const int top = kBarTop + away;
    c.fillRect(0, top, kWidth, kHeight - top, kBackground);
    if (_volumeOpen) {
        const int volume = shownVolume();
        ui::playbackIcon(c, ui::Playback::Volume, 24, top + 22, kOrange);
        ui::segmentedBar(c, 46, top + 13, 216, 18, max(volume, 0), 20);
        char value[8];
        snprintf(value, sizeof(value), volume >= 0 ? "%d" : "?", volume);
        ui::text(c, value, 308, top + 27, ui::Font::Body, kText, ui::Align::Right);
        return;
    }
    const float position = song.positionAt(DeviceService::clock());
    if (!isnan(position) && !isnan(song.duration) && song.duration > 0.0f) {
        const float part = constrain(position / song.duration, 0.0f, 1.0f);
        c.fillRect(10, top + 1, 300, 3, kPanelAlt);
        c.fillRect(10, top + 1, lroundf(300 * part), 3, kOrange);
    }
    const ui::Playback icons[kButtonCount] = {
        ui::Playback::Previous, song.playing ? ui::Playback::Pause : ui::Playback::Play,
        ui::Playback::Next, ui::Playback::Lyrics, ui::Playback::Volume};
    for (int i = 0; i < kButtonCount; ++i) {
        const int x = 160 + (i - 2) * 60;
        const bool selected = i == _button;
        const uint16_t fill = selected ? kOrange : kPanel;
        ui::box(c, x - 25, top + 10, 50, 28, fill, fill);
        ui::playbackIcon(c, icons[i], x, top + 23, selected ? kBackground : kOrange);
        if (i == kLyrics && lyricsOn()) {
            c.fillRect(x - 8, top + 33, 16, 2, selected ? kBackground : kText);  // Switched on
        }
    }
}
