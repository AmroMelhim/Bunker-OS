#include "screens/MusicScreen.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "screens/DeviceNotice.h"

using namespace theme;

namespace {

constexpr int kRowHeight = 16;
constexpr int kTextWidth = 298;
constexpr uint32_t kRedrawMs = 250;  // While playing, for the lyrics and the progress bar

const MediaState& media() { return os().devices.media(); }
bool ready() { return os().devices.mediaKnown() && os().network.status().wifi; }
// Some sources, such as radio, play without a title.
bool hasSong() { return media().song != 0 || media().playing; }

}  // namespace

void MusicScreen::onEnter() { os().devices.watch(DeviceService::Watch::Media); }

void MusicScreen::onExit() { os().devices.watch(DeviceService::Watch::Nothing); }

bool MusicScreen::plainLyrics() const
{
    const std::shared_ptr<const Lyrics>& lyrics = os().devices.lyrics();
    return lyrics != nullptr && lyrics->readable && !lyrics->synced;
}

int MusicScreen::visibleRows() const { return _scrolling ? 5 : 4; }

void MusicScreen::press()
{
    DeviceCommand command;
    command.kind = _scrolling || _button == kPlay ? DeviceCommand::Kind::Playback
                   : _button == kNext             ? DeviceCommand::Kind::Next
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
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight: {
            const int step = event == InputEvent::EncoderRight ? 1 : -1;
            int& value = _scrolling ? _firstRow : _button;
            const int last = _scrolling ? static_cast<int>(_rows.size()) - visibleRows()
                                        : kButtonCount - 1;
            const int next = constrain(value + step, 0, max(last, 0));
            if (next != value) {
                value = next;
                os().sound(Tone::Move);
            }
            return true;
        }
        case InputEvent::ConfirmPressed:
            press();
            return true;
        case InputEvent::ActionPressed:
            if (plainLyrics()) {
                _scrolling = !_scrolling;
                os().sound(Tone::Select);
            }
            return true;
        default:
            return false;
    }
}

void MusicScreen::update(uint32_t now)
{
    if (media().playing && now - _drawnAt >= kRedrawMs) {
        os().screens.invalidate();
    }
}

// The font has one width for every letter, so rows are counted in letters.
void MusicScreen::wrap(Canvas& c)
{
    const std::shared_ptr<const Lyrics>& lyrics = os().devices.lyrics();
    if (_wrapped == lyrics) {
        return;
    }
    _wrapped = lyrics;
    _rows.clear();
    _firstRow = 0;
    if (!plainLyrics()) {
        std::vector<Row>().swap(_rows);
        _scrolling = false;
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
    if (deviceNotice(c, "MUSIC", os().devices.mediaKnown(), true)) {
        return;
    }
    ui::statusBar(c, "MUSIC");
    if (!hasSong()) {
        ui::notice(c, "NOTHING PLAYING", "Start a song on your speaker, or ask me to play one.");
        ui::footer(c, "BACK", nullptr, nullptr);
        return;
    }
    wrap(c);
    const MediaState& song = media();
    ui::text(c, song.title[0] != '\0' ? song.title : "UNKNOWN SONG", 10, 38, ui::Font::Body, kText,
             ui::Align::Left, 300);
    ui::text(c, song.artist, 10, 53, ui::Font::Small, kTextDim, ui::Align::Left, 300);
    renderLyrics(c);
    if (!_scrolling) {
        renderButtons(c);
    }
    ui::footer(c, "BACK",
               _button == kPlay || _scrolling ? (song.playing ? "PAUSE" : "PLAY")
               : _button == kNext             ? "NEXT SONG"
                                              : "PREVIOUS SONG",
               !plainLyrics() ? nullptr : _scrolling ? "BUTTONS" : "SCROLL");
}

void MusicScreen::renderLyrics(Canvas& c)
{
    const std::shared_ptr<const Lyrics>& lyrics = os().devices.lyrics();
    const char* message = nullptr;
    switch (os().devices.lyricsState()) {
        case LyricsState::None: message = ""; break;
        case LyricsState::Loading: message = "Looking for lyrics..."; break;
        case LyricsState::Missing: message = "No lyrics for this song"; break;
        case LyricsState::Failed: message = "Lyrics not available now"; break;
        case LyricsState::Ready:
            if (lyrics == nullptr || !lyrics->readable) {
                message = "These lyrics use letters I can't show";
            }
            break;
    }
    if (message != nullptr) {
        os().face.draw(c, 160, 85, 0.36f, kBackground);
        ui::text(c, message, 160, 126, ui::Font::Small, kTextDim, ui::Align::Centre);
    } else if (lyrics->synced) {
        renderSynced(c);
    } else {
        renderPlain(c);
    }
}

void MusicScreen::renderSynced(Canvas& c)
{
    const Lyrics& lyrics = *os().devices.lyrics();
    // Raising the offset makes the song seem further along, so the lines come earlier.
    const float position =
        media().positionAt(DeviceService::clock()) + config::kLyricsOffsetMs / 1000.0f;
    const int current = isnan(position) ? -1 : lyrics.at(position);
    const int count = lyrics.count();

    if (current > 0) {
        ui::text(c, lyrics.line(current - 1).text, 160, 72, ui::Font::Small, kTextMuted,
                 ui::Align::Centre, 300);
    }
    const char* text = current >= 0 ? lyrics.line(current).text : "";
    if (text[0] == '\0') {
        ui::text(c, "...", 160, 97, ui::Font::Title, kOrange, ui::Align::Centre);
    } else {
        const bool oneRow = ui::textWidth(c, text, ui::Font::Body) <= kTextWidth;
        // A line of more than two rows turns its page while it is sung.
        float progress = 0.0f;
        if (current + 1 < count) {
            const float start = lyrics.line(current).time;
            const float length = lyrics.line(current + 1).time - start;
            progress = length > 0.0f ? (position - start) / length : 0.0f;
        }
        ui::pagedText(c, text, 160, oneRow ? 99 : 91, kTextWidth, 17, 2, ui::Font::Body, kOrange,
                      progress);
    }
    if (current + 1 < count) {
        ui::text(c, lyrics.line(current + 1).text, 160, 126, ui::Font::Small, kTextDim,
                 ui::Align::Centre, 300);
    }
}

void MusicScreen::renderPlain(Canvas& c)
{
    const int count = _rows.size();
    const int visible = visibleRows();
    _firstRow = constrain(_firstRow, 0, max(count - visible, 0));
    char text[64];
    for (int i = 0; i < visible && _firstRow + i < count; ++i) {
        const Row& row = _rows[_firstRow + i];
        const size_t length = min<size_t>(row.length, sizeof(text) - 1);
        memcpy(text, row.text, length);
        text[length] = '\0';
        ui::text(c, text, 10, 72 + i * kRowHeight, ui::Font::Body, _scrolling ? kText : kTextDim);
    }
    if (count > visible) {
        const int height = visible * kRowHeight - 2;
        const int bar = max(height * visible / count, 6);
        c.fillRect(313, 61, 3, height, kPanelAlt);
        c.fillRect(313, 61 + (height - bar) * _firstRow / (count - visible), 3, bar,
                   _scrolling ? kOrange : kTextMuted);
    }
}

void MusicScreen::renderButtons(Canvas& c)
{
    const MediaState& song = media();
    const float position = song.positionAt(DeviceService::clock());
    if (!isnan(position) && !isnan(song.duration) && song.duration > 0.0f) {
        const float part = constrain(position / song.duration, 0.0f, 1.0f);
        c.fillRect(10, 130, 300, 2, kPanelAlt);
        c.fillRect(10, 130, lroundf(300 * part), 2, kOrange);
    }
    const ui::Playback icons[kButtonCount] = {
        ui::Playback::Previous, song.playing ? ui::Playback::Pause : ui::Playback::Play,
        ui::Playback::Next};
    for (int i = 0; i < kButtonCount; ++i) {
        const int x = 160 + (i - 1) * 48;
        if (i == _button) {
            ui::panel(c, x - 18, 133, 37, 17, true);
        }
        ui::playbackIcon(c, icons[i], x, 141, i == _button ? kOrange : kTextDim);
    }
}
