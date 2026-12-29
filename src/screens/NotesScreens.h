// Voice notes: the list, the recorder and a saved note.
#pragma once

#include "core/Screen.h"
#include "ui/Ui.h"

class NotesScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    Expression face() const override { return Expression::Writing; }

private:
    ui::ListState _list;  // Row 0 is the new note or draft, then the notes, newest first
};

class NoteRecorderScreen : public Screen {
public:
    void onExit() override;
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;
    bool animated() const override;
    bool handlesVoice() const override { return true; }

private:
    void startSegment();
    void save();
    void renderWave(Canvas& c);
    void renderSegments(Canvas& c);

    static constexpr int kHistory = 60;
    uint8_t _history[kHistory] = {};
    int _next = 0;
    int _selected = 0;       // Segment
    int _knownSegments = 0;  // To select a new segment when it appears
    bool _previewing = false;
    bool _asking = false;    // Save or discard?
};

class NoteScreen : public Screen {
public:
    explicit NoteScreen(uint16_t id) : _id(id) {}
    void onExit() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return playing(); }

private:
    bool playing() const;

    uint16_t _id;
};
