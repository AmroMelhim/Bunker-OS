// The fonts have only the ASCII characters. This turns UTF-8 text from the server into the
// closest ASCII and drops what has no equivalent, such as emoji.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

inline const char* asciiFor(uint32_t code)
{
    static const char* const kLatin[] = {
        "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
        "D", "N", "O", "O", "O", "O", "O",  "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o",  "/", "o", "u", "u", "u", "u", "y", "th", "y"};
    if (code >= 0xC0 && code <= 0xFF) {
        return kLatin[code - 0xC0];
    }
    if (code >= 0x100 && code <= 0x17F) {
        // Latin letters of Turkish, Polish, Czech and others, without their marks
        static const char kExtended[] =
            "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOo"
            "OoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
        static const char kLetters[][2] = {
            "A", "C", "D", "E", "G", "H", "I", "J", "K", "L", "N", "O", "R", "S", "T", "U",
            "W", "Y", "Z", "a", "c", "d", "e", "g", "h", "i", "j", "k", "l", "n", "o", "r",
            "s", "t", "u", "w", "y", "z"};
        for (const char* letter : kLetters) {
            if (*letter == kExtended[code - 0x100]) {
                return letter;
            }
        }
    }
    switch (code) {
        case 0xA0: case 0x2009: case 0x202F: return " ";
        case 0xA3: return "GBP ";
        case 0xB7: case 0x2022: return "-";
        case 0xBD: return "1/2";
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2212: return "-";
        case 0x2014: case 0x2015: return " - ";
        case 0x2018: case 0x2019: case 0x2032: return "'";
        case 0x201C: case 0x201D: case 0x2033: return "\"";
        case 0x2026: return "...";
        case 0x20AA: return "NIS ";
        case 0x20AC: return "EUR ";
        default: return "";
    }
}

// True for characters that belong to words, unlike emoji and other symbols.
inline bool isLetter(uint32_t code)
{
    return (code >= 0xC0 && code < 0x300) || (code >= 0x370 && code < 0x2000) ||
           (code >= 0x2C00 && code < 0x2E00) || (code >= 0x3040 && code < 0xE000) ||
           (code >= 0xF900 && code < 0xFE00) || (code >= 0xFE70 && code < 0xFF00) ||
           (code >= 0x20000 && code < 0x40000);
}

// Also joins lines and repeated spaces. Text that doesn't fit is cut. lostLetters counts the
// letters that were dropped because they are in a script the fonts don't have.
inline void toPlainText(const char* utf8, char* out, size_t size, size_t* lostLetters = nullptr)
{
    size_t used = 0;
    size_t lost = 0;
    auto put = [&](char c) {
        if (c == ' ' && (used == 0 || out[used - 1] == ' ')) {
            return;
        }
        if (used + 1 < size) {
            out[used++] = c;
        }
    };
    const uint8_t* in = reinterpret_cast<const uint8_t*>(utf8);
    while (*in != 0) {
        const uint8_t first = *in++;
        if (first == '*' && *in == '*') {
            ++in;  // Markdown for bold
            continue;
        }
        if (first < 0x80) {
            put(first <= ' ' || first == 0x7F ? ' ' : static_cast<char>(first));
            continue;
        }
        const int extra = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
        uint32_t code = extra == 0 ? 0 : first & (0x3F >> extra);
        for (int i = 0; i < extra && (*in & 0xC0) == 0x80; ++i) {
            code = code << 6 | (*in++ & 0x3F);
        }
        const char* ascii = asciiFor(code);
        lost += *ascii == '\0' && isLetter(code) ? 1 : 0;
        for (const char* c = ascii; *c != '\0'; ++c) {
            put(*c);
        }
    }
    while (used > 0 && out[used - 1] == ' ') {
        --used;
    }
    out[used] = '\0';
    if (lostLetters != nullptr) {
        *lostLetters = lost;
    }
}
