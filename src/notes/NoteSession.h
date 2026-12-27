// Records the draft note segment by segment and hands finished notes to the notes service.
// It runs independently of the screens, so leaving the recorder never loses a segment.
#pragma once

#include "notes/NoteStore.h"
#include "services/NotesService.h"

class NoteSession {
public:
    enum class Result : uint8_t { Ok, NoMemory, TooManySegments, Unavailable };

    explicit NoteSession(INotesService& service) : _service(service) {}
    bool begin();
    void update(uint32_t now);

    Result startSegment();
    void stopSegment();
    bool recording() const { return _ticket != 0; }

    uint16_t save();  // 0 if it could not be saved; the draft is kept then
    void discard();
    void remove(uint16_t id);

    const NoteStore& store() const { return _store; }
    uint32_t draftSamples() const;  // Includes the segment being recorded
    uint32_t freeSamples() const;

private:
    void submitNext();

    INotesService& _service;
    NoteStore _store;
    uint32_t _ticket = 0;
    uint32_t _errorsBefore = 0;
    uint16_t _processing = 0;  // Note being handled by the service
};
