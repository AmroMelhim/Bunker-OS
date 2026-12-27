#include "screens/NotesScreens.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "screens/ConfirmScreen.h"

using namespace theme;

namespace {
// Never 0:00, which would look like an empty note.
void formatLength(char* out, size_t size, const Note& note)
{
    ui::formatTime(out, size, max(note.samples, config::kSampleRate));
}
}  // namespace

// ---- List ----

bool NotesScreen::onInput(InputEvent event)
{
    const NoteStore& store = os().notes.store();
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            if (_list.move(event == InputEvent::EncoderRight ? 1 : -1, store.count() + 1)) {
                os().sound(Tone::Move);
            }
            return true;
        case InputEvent::ConfirmPressed:
            os().sound(Tone::Select);
            if (_list.selected() == 0) {
                os().screens.push(std::unique_ptr<Screen>(new NoteRecorderScreen()));
            } else {
                const Note& note = store.at(store.count() - _list.selected());
                os().screens.push(std::unique_ptr<Screen>(new NoteScreen(note.id)));
            }
            return true;
        default:
            return false;
    }
}

void NotesScreen::render(Canvas& c)
{
    const NoteStore& store = os().notes.store();
    const int rows = store.count() + 1;
    while (_list.selected() >= rows) {
        _list.move(-1, _list.selected() + 1);  // A note was deleted
    }
    ui::statusBar(c, "NOTES");
    const int first = _list.firstVisible(ui::kVisibleRows);
    for (int i = 0; i < ui::kVisibleRows && first + i < rows; ++i) {
        const int row = first + i;
        char label[24];
        char value[12] = "+";
        if (row == 0) {
            snprintf(label, sizeof(label), store.hasDraft() ? "CONTINUE DRAFT" : "NEW NOTE");
            if (store.hasDraft()) {
                ui::formatTime(value, sizeof(value), store.draft().samples);
            }
        } else {
            const Note& note = store.at(store.count() - row);
            snprintf(label, sizeof(label), "NOTE %u", note.id);
            formatLength(value, sizeof(value), note);
        }
        ui::listRow(c, i, row == _list.selected(), label, value);
    }
    ui::scrollBar(c, first, rows);
    if (store.count() == 0) {
        ui::text(c, "Saved notes appear here.", 160, 86, ui::Font::Small, kTextMuted,
                 ui::Align::Centre);
    }
    if (rows < ui::kVisibleRows) {
        ui::text(c, "Notes are lost when the robot restarts.", 160, 143, ui::Font::Small,
                 kTextMuted, ui::Align::Centre);
    }
    ui::footer(c, "BACK", "OPEN", nullptr);
}

// ---- Recorder ----

void NoteRecorderScreen::onExit()
{
    // The draft stays in the session, also when the screen is left by holding red.
    os().notes.stopSegment();
    if (_previewing) {
        os().audio.cancel();
    }
}

void NoteRecorderScreen::startSegment()
{
    _asking = _previewing = false;
    switch (os().notes.startSegment()) {
        case NoteSession::Result::Ok:
            return;
        case NoteSession::Result::NoMemory:
            os().screens.toast("MEMORY FULL");
            break;
        case NoteSession::Result::TooManySegments:
            os().screens.toast("TOO MANY SEGMENTS");
            break;
        case NoteSession::Result::Unavailable:
            os().screens.toast("NO MEMORY FOR NOTES");
            break;
    }
    os().audio.cancel();
    os().sound(Tone::Error);
}

void NoteRecorderScreen::save()
{
    if (os().notes.save() == 0) {
        _asking = false;
        os().sound(Tone::Error);
        os().screens.toast("TOO MANY NOTES");
        return;
    }
    os().audio.cancel();
    os().face.react(Expression::Happy, 1800);
    os().sound(Tone::Select);
    os().screens.toast("NOTE SAVED");
    os().screens.pop();
}

bool NoteRecorderScreen::onInput(InputEvent event)
{
    NoteSession& notes = os().notes;
    const Note& draft = notes.store().draft();
    if (event == InputEvent::VoicePressed) {
        startSegment();
        return true;
    }
    if (event == InputEvent::VoiceReleased) {
        notes.stopSegment();
        return true;
    }
    if (notes.recording()) {
        return true;  // Only the release ends a segment
    }
    if (_asking) {
        if (event == InputEvent::ConfirmPressed) {
            save();
        } else if (event == InputEvent::ActionPressed) {
            notes.discard();
            os().sound(Tone::Back);
            os().screens.toast("DISCARDED");
            os().screens.pop();
        } else if (event == InputEvent::BackPressed) {
            _asking = false;
            os().sound(Tone::Back);
        }
        return true;
    }
    switch (event) {
        case InputEvent::BackPressed:
            if (!notes.store().hasDraft()) {
                return false;
            }
            if (_previewing) {
                os().audio.cancel();
                _previewing = false;
            }
            _asking = true;
            os().sound(Tone::Select);
            return true;
        case InputEvent::ActionPressed:
            if (notes.store().hasDraft()) {
                save();
            } else {
                os().sound(Tone::Error);
            }
            return true;
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight: {
            const int next = _selected + (event == InputEvent::EncoderRight ? 1 : -1);
            if (next >= 0 && next < draft.segmentCount) {
                _selected = next;
                if (_previewing) {
                    os().audio.play(notes.store().segmentAudio(draft, _selected),
                                    draft.segments[_selected]);
                } else {
                    os().sound(Tone::Move);
                }
            }
            return true;
        }
        case InputEvent::ConfirmPressed:
            if (_previewing) {
                os().audio.cancel();
                _previewing = false;
            } else if (draft.segmentCount > 0) {
                os().audio.play(notes.store().segmentAudio(draft, _selected),
                                draft.segments[_selected]);
                _previewing = true;
            }
            return true;
        default:
            return false;
    }
}

void NoteRecorderScreen::update(uint32_t)
{
    const int segments = os().notes.store().draft().segmentCount;
    if (segments != _knownSegments) {
        _knownSegments = segments;
        _selected = max(0, segments - 1);
        os().screens.invalidate();
    }
    if (_previewing && os().audio.snapshot().activity == AudioActivity::Idle) {
        _previewing = false;
        os().screens.invalidate();
    }
}

void NoteRecorderScreen::render(Canvas& c)
{
    NoteSession& notes = os().notes;
    const Note& draft = notes.store().draft();
    const bool recording = notes.recording();
    ui::statusBar(c, "NEW NOTE");
    os().face.draw(c, 60, 56, 0.52f, kBackground);

    char value[32];
    ui::text(c, recording ? "RECORDING" : _previewing ? "PLAYING" : draft.segmentCount > 0
                                                                        ? "PAUSED"
                                                                        : "HOLD ORANGE",
             128, 44, ui::Font::Body, recording ? kRed : kOrange);
    ui::formatTime(value, sizeof(value), notes.draftSamples());
    ui::text(c, value, 126, 82, ui::Font::Huge, kText);
    const int count = draft.segmentCount + (recording ? 1 : 0);
    snprintf(value, sizeof(value), "%d PART%s", count, count == 1 ? "" : "S");
    ui::text(c, value, 308, 66, ui::Font::Small, kTextDim, ui::Align::Right);
    char left[12];
    ui::formatTime(left, sizeof(left), notes.freeSamples());
    snprintf(value, sizeof(value), "%s LEFT", left);
    ui::text(c, value, 308, 82, ui::Font::Small,
             notes.freeSamples() < 15 * config::kSampleRate ? kRed : kTextMuted, ui::Align::Right);

    if (recording) {
        renderWave(c);
        ui::footer(c, nullptr, "RELEASE TO PAUSE", nullptr);
    } else {
        renderSegments(c);
        ui::footer(c, "BACK",
                   draft.segmentCount == 0 ? nullptr : _previewing ? "STOP" : "PLAY PART",
                   draft.segmentCount == 0 ? nullptr : "SAVE");
    }
    if (_asking) {
        ui::panel(c, 30, 40, 260, 78, true);
        ui::text(c, "SAVE THIS NOTE?", 160, 74, ui::Font::Title, kText, ui::Align::Centre);
        ui::text(c, "Discarding can't be undone.", 160, 100, ui::Font::Small, kTextDim,
                 ui::Align::Centre);
        c.fillRect(0, kContentBottom, kWidth, kBarHeight, kBackground);
        ui::footer(c, "GO ON", "SAVE", "DISCARD");
    }
}

bool NoteRecorderScreen::animated() const { return os().notes.recording() || _previewing; }

void NoteRecorderScreen::renderWave(Canvas& c)
{
    _history[_next] = os().audio.snapshot().level.levelPercent;
    _next = (_next + 1) % kHistory;
    for (int i = 0; i < kHistory; ++i) {
        const int height = 2 + _history[(_next + i) % kHistory] * 38 / 100;
        c.fillRect(10 + i * 5, 120 - height / 2, 3, height, kOrange);
    }
}

// One block per segment, sized by its length, with the selected one marked.
void NoteRecorderScreen::renderSegments(Canvas& c)
{
    const Note& draft = os().notes.store().draft();
    if (draft.segmentCount == 0) {
        ui::text(c, "Hold to record, release to pause.", 160, 114, ui::Font::Small, kTextDim,
                 ui::Align::Centre);
        ui::text(c, "Hold again to add more.", 160, 132, ui::Font::Small, kTextDim,
                 ui::Align::Centre);
        return;
    }
    constexpr int kWidthAll = 300;
    const int minimum = 4;
    const int shared = kWidthAll - draft.segmentCount * minimum;
    int x = 10;
    for (int i = 0; i < draft.segmentCount; ++i) {
        const int width =
            minimum + static_cast<int>(static_cast<uint64_t>(shared) * draft.segments[i] /
                                       draft.samples);
        const bool selected = i == _selected;
        c.fillRect(x, 100, max(2, width - 2), 18, selected ? kOrange : kPanelAlt);
        x += width;
    }
    char label[32];
    snprintf(label, sizeof(label), "Part %d of %d, %.1f s", _selected + 1, draft.segmentCount,
             static_cast<float>(draft.segments[_selected]) / config::kSampleRate);
    ui::text(c, label, 160, 138, ui::Font::Small, kTextDim, ui::Align::Centre);
}

// ---- Saved note ----

bool NoteScreen::playing() const
{
    return os().audio.snapshot().activity == AudioActivity::Playing;
}

void NoteScreen::onExit()
{
    if (playing()) {
        os().audio.cancel();
    }
}

bool NoteScreen::onInput(InputEvent event)
{
    const NoteStore& store = os().notes.store();
    const Note* note = store.find(_id);
    switch (event) {
        case InputEvent::ConfirmPressed:
            if (playing()) {
                os().audio.cancel();
            } else if (note != nullptr) {
                os().audio.play(store.audio(*note), note->samples);
            }
            return true;
        case InputEvent::ActionPressed: {
            os().audio.cancel();
            os().sound(Tone::Select);
            const uint16_t id = _id;
            os().screens.push(std::unique_ptr<Screen>(
                new ConfirmScreen("DELETE NOTE?", "This can't be undone.", [id] {
                    os().notes.remove(id);
                    os().sound(Tone::Back);
                    os().screens.pop();  // The deleted note's page
                })));
            return true;
        }
        default:
            return false;
    }
}

void NoteScreen::render(Canvas& c)
{
    const Note* note = os().notes.store().find(_id);
    if (note == nullptr) {
        return;
    }
    const AudioSnapshot audio = os().audio.snapshot();
    char value[32];
    snprintf(value, sizeof(value), "NOTE %u", note->id);
    ui::statusBar(c, value);
    os().face.draw(c, 60, 56, 0.52f, kBackground);
    formatLength(value, sizeof(value), *note);
    ui::text(c, value, 126, 66, ui::Font::Huge, kText);
    snprintf(value, sizeof(value), "%d PART%s", note->segmentCount,
             note->segmentCount == 1 ? "" : "S");
    ui::text(c, value, 128, 86, ui::Font::Small, kTextDim);
    const bool active = audio.activity == AudioActivity::Playing && audio.lengthSamples > 0;
    ui::segmentedBar(c, 10, 100, 302, 10,
                     active ? static_cast<int>(static_cast<uint64_t>(audio.positionSamples) * 100 /
                                               audio.lengthSamples)
                            : 0,
                     30);
    ui::text(c, note->processed ? "Simulated: not turned into text yet." : "Simulated processing...",
             160, 134, ui::Font::Small, kTextMuted, ui::Align::Centre);
    ui::footer(c, "BACK", active ? "STOP" : "PLAY", "DELETE");
}
