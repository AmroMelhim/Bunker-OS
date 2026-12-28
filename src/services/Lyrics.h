// The lyrics of one song, in memory from the external PSRAM where the board has it.
#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

namespace bigmemory {

inline void* allocate(size_t size)
{
#ifdef ESP_PLATFORM
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    return malloc(size);
#endif
}

inline void* resize(void* memory, size_t size)
{
#ifdef ESP_PLATFORM
    return heap_caps_realloc(memory, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    return realloc(memory, size);
#endif
}

inline void release(void* memory) { free(memory); }

}  // namespace bigmemory

class Lyrics {
public:
    static constexpr int kMostLines = 400;

    struct Line {
        float time;  // Seconds. Unused in plain lyrics
        const char* text;
    };

    Lyrics() = default;
    ~Lyrics() { bigmemory::release(_memory); }
    Lyrics(const Lyrics&) = delete;
    Lyrics& operator=(const Lyrics&) = delete;

    bool reserve(int lines, size_t textSize)
    {
        _capacity = lines * sizeof(Line) + textSize;
        _memory = static_cast<char*>(bigmemory::allocate(_capacity));
        _used = lines * sizeof(Line);
        return _memory != nullptr;
    }
    // Room for the next line's text. Finish it with add().
    char* room() { return _memory + _used; }
    size_t roomSize() const { return _capacity - _used; }
    void add(float time, size_t length)
    {
        reinterpret_cast<Line*>(_memory)[_count++] = {time, _memory + _used};
        _used += length + 1;
    }

    int count() const { return _count; }
    const Line& line(int index) const { return reinterpret_cast<const Line*>(_memory)[index]; }

    // The last line that has started, or -1 before the first one.
    int at(float seconds) const
    {
        int low = 0;
        int high = _count;
        while (low < high) {
            const int middle = (low + high) / 2;
            if (line(middle).time <= seconds) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        return low - 1;
    }

    uint64_t song = 0;
    bool synced = false;
    bool readable = true;  // False when most letters are in a script the fonts don't have

private:
    char* _memory = nullptr;
    size_t _capacity = 0;
    size_t _used = 0;
    int _count = 0;
};
