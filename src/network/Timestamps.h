// Reads the two time formats the server sends. All results are seconds since 1970 in UTC.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

inline int64_t utcSeconds(int year, int month, int day, int hour, int minute, int second)
{
    // Counts from March, so the leap day is the last day of the year.
    const int y = month <= 2 ? year - 1 : year;
    const int m = month <= 2 ? month + 9 : month - 3;
    const int64_t days = 365LL * y + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + day - 719469;
    return days * 86400 + hour * 3600 + minute * 60 + second;
}

// "2026-12-28T01:30:00+00:00", with optional fractions and Z. Returns 0 when it isn't valid.
inline int64_t parseIsoTime(const char* text)
{
    int year, month, day, hour, minute, second;
    int used = 0;
    if (sscanf(text, "%4d-%2d-%2dT%2d:%2d:%2d%n", &year, &month, &day, &hour, &minute, &second,
               &used) != 6 ||
        month < 1 || month > 12) {
        return 0;
    }
    const char* zone = text + used;
    if (*zone == '.') {
        zone += 1 + strspn(zone + 1, "0123456789");
    }
    int offset = 0;
    if (*zone == '+' || *zone == '-') {
        int hours = 0;
        int minutes = 0;
        if (sscanf(zone + 1, "%2d:%2d", &hours, &minutes) != 2) {
            return 0;
        }
        offset = (hours * 60 + minutes) * (*zone == '-' ? -60 : 60);
    }
    return utcSeconds(year, month, day, hour, minute, second) - offset;
}

// The Date header, "Mon, 28 Dec 2026 01:12:50 GMT". Returns 0 when it isn't valid.
inline int64_t parseHttpDate(const char* text)
{
    static const char kMonths[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char name[4] = "";
    int year, day, hour, minute, second;
    if (sscanf(text, " %*3s, %2d %3s %4d %2d:%2d:%2d", &day, name, &year, &hour, &minute,
               &second) != 6) {
        return 0;
    }
    const char* found = strstr(kMonths, name);
    if (strlen(name) != 3 || found == nullptr || (found - kMonths) % 3 != 0) {
        return 0;
    }
    return utcSeconds(year, static_cast<int>(found - kMonths) / 3 + 1, day, hour, minute, second);
}
