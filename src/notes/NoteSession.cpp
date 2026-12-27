#include "notes/NoteSession.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "esp_heap_caps.h"

namespace {
constexpr uint32_t kMinSegment = config::kMinRecordingMs * config::kSampleRate / 1000;
}

bool NoteSession::begin()
{
    constexpr uint32_t kCapacity = config::kNotesSeconds * config::kSampleRate;
    int16_t* memory = static_cast<int16_t*>(
        heap_caps_malloc(kCapacity * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    _store.begin(memory, kCapacity);
    return memory != nullptr;
}

NoteSession::Result NoteSession::startSegment()
{
    if (_store.freeSamples() == 0 && !_store.hasDraft() && _store.count() == 0) {
        return Result::Unavailable;
    }
    if (recording()) {
        return Result::Ok;
    }
    if (!_store.canAddSegment()) {
        return Result::TooManySegments;
    }
    if (_store.freeSamples() < kMinSegment) {
        return Result::NoMemory;
    }
    _errorsBefore = os().audio.snapshot().errorCount;
    _ticket = os().audio.startRecording(_store.freeSpace(), _store.freeSamples());
    return Result::Ok;
}

void NoteSession::stopSegment()
{
    if (recording()) {
        os().audio.stopRecording();
    }
}

void NoteSession::update(uint32_t now)
{
    if (recording()) {
        const AudioSnapshot audio = os().audio.snapshot();
        if (audio.finishedTicket == _ticket) {
            _ticket = 0;
            const bool failed = audio.errorCount != _errorsBefore;
            const bool usable = audio.finishedSamples >= kMinSegment;
            if (usable) {
                _store.addSegment(audio.finishedSamples);
            }
            if (failed) {
                os().face.react(Expression::Error, 3000);
                os().screens.toast(usable ? "AUDIO ERROR, PART KEPT" : "AUDIO ERROR");
            } else if (!usable) {
                os().screens.toast("HOLD ORANGE TO RECORD");
            } else {
                if (_store.freeSamples() < kMinSegment) {
                    os().sound(Tone::Error);
                    os().screens.toast("MEMORY FULL: SAVE NOW");
                }
            }
        }
    }

    _service.update(now);
    if (_processing != 0 && _service.state() == RequestState::Success) {
        _store.setProcessed(_processing);
        _processing = 0;
        _service.cancel();
        os().screens.invalidate();
    }
    submitNext();
}

void NoteSession::submitNext()
{
    for (int i = 0; _processing == 0 && i < _store.count(); ++i) {
        const Note& note = _store.at(i);
        if (!note.processed) {
            _processing = note.id;
            _service.submit(_store.audio(note), note.samples);
        }
    }
}

uint16_t NoteSession::save() { return recording() ? 0 : _store.saveDraft(); }

void NoteSession::discard()
{
    if (!recording()) {
        os().audio.cancel();
        _store.discardDraft();
    }
}

void NoteSession::remove(uint16_t id)
{
    // Removing moves audio in memory, so nothing may be reading or writing it.
    if (recording()) {
        return;
    }
    os().audio.cancel();
    if (_processing != 0) {
        _service.cancel();  // Resubmitted from its new place, unless it is the removed one
        _processing = 0;
    }
    _store.remove(id);
}

uint32_t NoteSession::draftSamples() const
{
    return _store.draft().samples + (recording() ? os().audio.snapshot().positionSamples : 0);
}

uint32_t NoteSession::freeSamples() const
{
    const uint32_t used = recording() ? os().audio.snapshot().positionSamples : 0;
    const uint32_t free = _store.freeSamples();
    return free > used ? free - used : 0;
}
