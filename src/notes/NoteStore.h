// Keeps the recorded audio of the draft and all saved notes in one fixed block of memory.
// No hardware access, so it runs in host tests.
//
// Notes lie back to back in the order they were saved, and the draft follows them. Nothing is
// ever overwritten: when the block is full, recording stops and the user is told.
#pragma once

#include <stdint.h>
#include <string.h>

struct Note {
    static constexpr int kMaxSegments = 32;

    uint16_t id = 0;
    bool processed = false;  // The notes service has finished with it
    uint32_t start = 0;      // Position in the audio block, in samples
    uint32_t samples = 0;
    int segmentCount = 0;
    uint32_t segments[kMaxSegments] = {};  // Length of each segment, in samples
};

class NoteStore {
public:
    static constexpr int kMaxNotes = 20;

    void begin(int16_t* memory, uint32_t capacity)
    {
        _memory = memory;
        _capacity = memory != nullptr ? capacity : 0;
    }

    // Draft
    const Note& draft() const { return _draft; }
    bool hasDraft() const { return _draft.segmentCount > 0; }
    bool canAddSegment() const { return _draft.segmentCount < Note::kMaxSegments; }
    int16_t* freeSpace() { return _memory + _draft.start + _draft.samples; }
    uint32_t freeSamples() const { return _capacity - _draft.start - _draft.samples; }

    // The audio must already be at freeSpace().
    bool addSegment(uint32_t samples)
    {
        if (!canAddSegment() || samples == 0 || samples > freeSamples()) {
            return false;
        }
        _draft.segments[_draft.segmentCount++] = samples;
        _draft.samples += samples;
        return true;
    }

    void discardDraft() { clearDraft(); }

    // Returns the new note's id, or 0 if there is no draft or the list is full.
    uint16_t saveDraft()
    {
        if (!hasDraft() || _count >= kMaxNotes) {
            return 0;
        }
        _draft.id = _nextId++;
        _notes[_count++] = _draft;
        clearDraft();
        return _notes[_count - 1].id;
    }

    // Saved notes, oldest first
    int count() const { return _count; }
    const Note& at(int index) const { return _notes[index]; }
    const int16_t* audio(const Note& note) const { return _memory + note.start; }

    const int16_t* segmentAudio(const Note& note, int segment) const
    {
        uint32_t start = note.start;
        for (int i = 0; i < segment; ++i) {
            start += note.segments[i];
        }
        return _memory + start;
    }

    const Note* find(uint16_t id) const
    {
        const int index = indexOf(id);
        return index < 0 ? nullptr : &_notes[index];
    }

    void setProcessed(uint16_t id)
    {
        const int index = indexOf(id);
        if (index >= 0) {
            _notes[index].processed = true;
        }
    }

    // Moves later audio, the draft included, down over the removed note.
    void remove(uint16_t id)
    {
        const int index = indexOf(id);
        if (index < 0) {
            return;
        }
        const uint32_t start = _notes[index].start;
        const uint32_t removed = _notes[index].samples;
        const uint32_t end = _draft.start + _draft.samples;
        memmove(_memory + start, _memory + start + removed,
                (end - start - removed) * sizeof(int16_t));
        for (int i = index; i + 1 < _count; ++i) {
            _notes[i] = _notes[i + 1];
            _notes[i].start -= removed;
        }
        --_count;
        _draft.start -= removed;
    }

private:
    int indexOf(uint16_t id) const
    {
        for (int i = 0; i < _count; ++i) {
            if (_notes[i].id == id) {
                return i;
            }
        }
        return -1;
    }

    void clearDraft()
    {
        _draft = Note();
        _draft.start = _count > 0 ? _notes[_count - 1].start + _notes[_count - 1].samples : 0;
    }

    int16_t* _memory = nullptr;
    uint32_t _capacity = 0;
    Note _draft;
    Note _notes[kMaxNotes];
    int _count = 0;
    uint16_t _nextId = 1;
};
