#include <string>
#include <unity.h>

#include "network/PlainText.h"
#include "network/Timestamps.h"
#include "services/DeviceState.h"
#include "services/Lyrics.h"
#include "services/Weather.h"

void setUp() {}
void tearDown() {}

namespace {

using Kind = DeviceCommand::Kind;

DeviceCommand make(Kind kind, uint32_t at = 0)
{
    DeviceCommand command;
    command.kind = kind;
    command.at = at;
    return command;
}

AcState ac()
{
    AcState state;
    state.lowest = 16.0f;
    state.highest = 32.0f;
    state.step = 0.5f;
    state.temperature = 22.0f;
    return state;
}

}  // namespace

void test_times()
{
    TEST_ASSERT_EQUAL_INT64(0, utcSeconds(1970, 1, 1, 0, 0, 0));
    TEST_ASSERT_EQUAL_INT64(951827696, utcSeconds(2000, 2, 29, 12, 34, 56));
    const int64_t expected = 1798421400;  // 2026-12-28 01:30:00 UTC
    TEST_ASSERT_EQUAL_INT64(expected, parseIsoTime("2026-12-28T01:30:00+00:00"));
    TEST_ASSERT_EQUAL_INT64(expected, parseIsoTime("2026-12-28T01:30:00.123456Z"));
    TEST_ASSERT_EQUAL_INT64(expected, parseIsoTime("2026-12-28T03:30:00+02:00"));
    TEST_ASSERT_EQUAL_INT64(expected, parseHttpDate(" Mon, 28 Dec 2026 01:30:00 GMT"));
    TEST_ASSERT_EQUAL_INT64(0, parseIsoTime("soon"));
    TEST_ASSERT_EQUAL_INT64(0, parseHttpDate(" Mon, 28 Foo 2026 01:30:00 GMT"));
}

void test_temperature_steps()
{
    const AcState state = ac();
    TEST_ASSERT_EQUAL_FLOAT(22.5f, state.stepped(22.0f, true));
    TEST_ASSERT_EQUAL_FLOAT(21.5f, state.stepped(22.0f, false));
    TEST_ASSERT_EQUAL_FLOAT(32.0f, state.stepped(32.0f, true));
    TEST_ASSERT_EQUAL_FLOAT(16.0f, state.stepped(16.0f, false));
    TEST_ASSERT_EQUAL_FLOAT(22.5f, state.stepped(22.3f, true));  // Back onto the scale
    TEST_ASSERT_EQUAL_FLOAT(22.0f, state.stepped(22.3f, false));
    float value = 16.0f;
    int steps = 0;
    for (; value < 32.0f && steps < 100; ++steps) {
        value = state.stepped(value, true);
    }
    TEST_ASSERT_EQUAL(32, steps);
    AcState tenths = ac();
    tenths.step = 0.1f;
    value = 16.0f;
    for (steps = 0; value < 32.0f && steps < 500; ++steps) {
        value = tenths.stepped(value, true);
    }
    TEST_ASSERT_EQUAL(160, steps);
    AcState unknown;
    TEST_ASSERT_FALSE(unknown.adjustable());
    TEST_ASSERT_TRUE(state.adjustable());
}

void test_commands_change_the_state()
{
    HomeState home;
    DeviceCommand command = make(Kind::Warmth);
    command.level = Level::High;
    command.applyTo(home);
    TEST_ASSERT_TRUE(home.bulbOn);
    TEST_ASSERT_EQUAL(static_cast<int>(Level::High), static_cast<int>(home.warmth));
    TEST_ASSERT_EQUAL(static_cast<int>(Level::Unknown), static_cast<int>(home.brightness));

    command = make(Kind::TimerOff, 0xFFFFFFF0u);  // The clock wraps around during the timer
    command.minutes = 30;
    command.applyTo(home);
    TEST_ASSERT_EQUAL(30, home.ac.offTimer.minutesLeft(0xFFFFFFF0u));
    TEST_ASSERT_EQUAL(29, home.ac.offTimer.minutesLeft(60000));
    TEST_ASSERT_EQUAL(0, home.ac.offTimer.minutesLeft(30 * 60000));
    TEST_ASSERT_EQUAL(0, home.ac.onTimer.minutesLeft(0));
    make(Kind::TimerCancel).applyTo(home);
    TEST_ASSERT_EQUAL(0, home.ac.offTimer.minutesLeft(0));

    TEST_ASSERT_TRUE(make(Kind::Lamp).replaces(make(Kind::Lamp)));
    TEST_ASSERT_FALSE(make(Kind::Lamp).replaces(make(Kind::Bulb)));
    TEST_ASSERT_FALSE(make(Kind::Next).replaces(make(Kind::Next)));
}

void test_song_position()
{
    MediaState media;
    media.playing = true;
    media.position = 10.0f;
    media.duration = 20.0f;
    media.at = 1000;
    TEST_ASSERT_EQUAL_FLOAT(12.5f, media.positionAt(3500));
    TEST_ASSERT_EQUAL_FLOAT(20.0f, media.positionAt(60000));
    make(Kind::Playback, 3000).applyTo(media);  // Pause
    TEST_ASSERT_FALSE(media.playing);
    TEST_ASSERT_EQUAL_FLOAT(12.0f, media.positionAt(9000));
    DeviceCommand resume = make(Kind::Playback, 9000);
    resume.on = true;
    resume.applyTo(media);
    TEST_ASSERT_EQUAL_FLOAT(13.0f, media.positionAt(10000));
    media.position = NAN;
    TEST_ASSERT_TRUE(isnan(media.positionAt(10000)));
}

void test_position_follows_small_differences_gently()
{
    MediaState before;
    before.playing = true;
    before.song = 1;
    before.position = 10.0f;
    MediaState now = before;
    now.at = 3000;
    now.position = 13.5f;
    now.follow(before);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 13.15f, now.position);
    now.position = 60.0f;  // Someone jumped to another place in the song
    now.follow(before);
    TEST_ASSERT_EQUAL_FLOAT(60.0f, now.position);
}

void test_songs_are_told_apart()
{
    TEST_ASSERT_TRUE(songId("", "") == 0);
    TEST_ASSERT_TRUE(songId("a", "b") == songId("a", "b"));
    TEST_ASSERT_TRUE(songId("ab", "") != songId("a", "b"));
    TEST_ASSERT_TRUE(songId("أغنية", "x") != songId("كلمات", "x"));
}

void test_current_line()
{
    Lyrics lyrics;
    TEST_ASSERT_TRUE(lyrics.reserve(3, 64));
    const char* const texts[] = {"one", "", "three"};
    const float times[] = {5.0f, 8.0f, 8.0f};
    for (int i = 0; i < 3; ++i) {
        strcpy(lyrics.room(), texts[i]);
        lyrics.add(times[i], strlen(texts[i]));
    }
    TEST_ASSERT_EQUAL(-1, lyrics.at(4.9f));
    TEST_ASSERT_EQUAL(0, lyrics.at(5.0f));
    TEST_ASSERT_EQUAL(2, lyrics.at(8.0f));
    TEST_ASSERT_EQUAL(2, lyrics.at(500.0f));
    TEST_ASSERT_EQUAL_STRING("", lyrics.line(1).text);
    TEST_ASSERT_EQUAL_STRING("three", lyrics.line(2).text);
}

void test_letters_the_fonts_lack()
{
    char out[64];
    size_t lost = 9;
    toPlainText("Şarkı żółć Dvořák", out, sizeof(out), &lost);
    TEST_ASSERT_EQUAL_STRING("Sarki zolc Dvorak", out);
    TEST_ASSERT_EQUAL(0, lost);
    toPlainText("♪ la la ♪ 😀", out, sizeof(out), &lost);
    TEST_ASSERT_EQUAL_STRING("la la", out);
    TEST_ASSERT_EQUAL(0, lost);
    toPlainText("שיר hi", out, sizeof(out), &lost);
    TEST_ASSERT_EQUAL_STRING("hi", out);
    TEST_ASSERT_EQUAL(3, lost);
}

void test_volume()
{
    MediaState media;
    TEST_ASSERT_EQUAL_INT(-1, media.volume);
    DeviceCommand command = make(Kind::Volume);
    command.volume = 35;
    command.applyTo(media);
    TEST_ASSERT_EQUAL_INT(35, media.volume);
}

void test_ac_out_of_reach()
{
    AcState state = ac();
    TEST_ASSERT_FALSE(state.known());
    state.modes.add("off");
    state.modes.add("cool");
    strcpy(state.mode, "cool");
    TEST_ASSERT_TRUE(state.known());
    strcpy(state.mode, "unavailable");
    TEST_ASSERT_FALSE(state.known());
}

void test_moods_do_not_repeat()
{
    const Mood moods[] = {{Expression::Cold, 1}, {Expression::Rainy, 3}};
    for (uint32_t roll = 0; roll < 20; ++roll) {
        TEST_ASSERT_TRUE(pickMood(moods, 2, roll, Expression::Cold) == Expression::Rainy);
    }
    TEST_ASSERT_TRUE(pickMood(moods, 1, 7, Expression::Cold) == Expression::Cold);  // Only one
    TEST_ASSERT_TRUE(pickMood(moods, 0, 7, Expression::Cold) == Expression::Idle);
}

namespace {

Weather sky(int now, const char* flags, bool day = true)
{
    Weather weather;
    weather.now = now;
    weather.isDay = day;
    for (; *flags != '\0'; ++flags) {
        (*flags == 'c'   ? weather.clear
         : *flags == 'o' ? weather.clouds
         : *flags == 'r' ? weather.rain
         : *flags == 's' ? weather.snow
         : *flags == 'w' ? weather.wind
                         : weather.storm) = true;
    }
    return weather;
}

struct Shown {
    int most = 0;
    int times[static_cast<int>(Expression::Count)] = {};
    int of(Expression face) const { return times[static_cast<int>(face)]; }
};

// An hour of it, 50 ms at a time
Shown watch(const Weather& weather)
{
    Mood moods[kMostWeatherMoods];
    const int count = weatherMoods(weather, moods);
    TEST_ASSERT_TRUE(count >= 2 && count <= kMostWeatherMoods);
    MoodCycle cycle;
    Shown shown;
    uint32_t seed = 1;
    for (int i = 0; i < 72000; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const Expression face = cycle.at(i * 50, moods, count, 0, (seed >> 8) % 1000000);
        ++shown.times[static_cast<int>(face)];
    }
    for (int i = 0; i < static_cast<int>(Expression::Count); ++i) {
        shown.most = shown.times[i] > shown.times[shown.most] ? i : shown.most;
    }
    return shown;
}

}  // namespace

void test_weather_faces()
{
    struct Case {
        const char* flags;
        bool day;
        Expression most;
        const char* name;
    };
    const Case cases[] = {
        {"tsrwoc", true, Expression::Stormy, "STORM"}, {"tr", false, Expression::Stormy, "STORM"},
        {"srwoc", true, Expression::Snowy, "SNOW"},    {"rwoc", true, Expression::Rainy, "RAIN"},
        {"woc", true, Expression::Windy, "WINDY"},     {"oc", true, Expression::Cloudy, "CLOUDY"},
        {"c", true, Expression::Sunny, "SUNNY"},       {"c", false, Expression::Moonlit, "CLEAR"},
    };
    for (const Case& test : cases) {
        for (int now : {-20, 5, 18, 35}) {
            const Weather weather = sky(now, test.flags, test.day);
            const Shown shown = watch(weather);
            TEST_ASSERT_EQUAL_INT(static_cast<int>(test.most), shown.most);
            TEST_ASSERT_EQUAL_STRING(test.name, weather.name());
            TEST_ASSERT_EQUAL(now < kColdBelow, shown.of(Expression::Cold) > 0);
            TEST_ASSERT_EQUAL(now >= kHotFrom, shown.of(Expression::Sweating) > 0);
            TEST_ASSERT_TRUE(test.day || shown.of(Expression::Sunny) == 0);
        }
    }
    // Nothing special in the sky
    TEST_ASSERT_EQUAL_INT(static_cast<int>(Expression::Idle), watch(sky(18, "")).most);
    TEST_ASSERT_EQUAL_STRING("COLD", sky(5, "").name());
    TEST_ASSERT_EQUAL_STRING("HOT", sky(30, "").name());
    TEST_ASSERT_EQUAL_STRING("MILD", sky(18, "").name());
    watch(sky(5, ""));
}

void test_weather_gets_too_old()
{
    TEST_ASSERT_FALSE(Weather().usable(0));  // None yet
    Weather weather;
    weather.received = utcSeconds(2026, 12, 29, 10, 0, 0);
    weather.updated = weather.received - 600;
    weather.at = 4294967000u;  // The robot's clock starts again soon after
    const auto after = [&weather](int seconds) { return weather.at + seconds * 1000u; };
    TEST_ASSERT_EQUAL_INT(600, static_cast<int>(weather.age(after(0))));
    TEST_ASSERT_EQUAL_INT(4200, static_cast<int>(weather.age(after(3600))));
    TEST_ASSERT_TRUE(weather.usable(after(3 * 3600 - 601)));
    TEST_ASSERT_FALSE(weather.usable(after(3 * 3600 - 600)));

    // Midnight in winter is 22:00 UTC, in summer 21:00
    weather.received = weather.updated = utcSeconds(2026, 12, 29, 21, 50, 0);
    TEST_ASSERT_TRUE(weather.usable(after(599)));
    TEST_ASSERT_FALSE(weather.usable(after(600)));
    weather.received = weather.updated = utcSeconds(2026, 7, 1, 20, 50, 0);
    TEST_ASSERT_TRUE(weather.usable(after(599)));
    TEST_ASSERT_FALSE(weather.usable(after(600)));
    // Read just after midnight, but fetched by the server just before: still today's
    weather.received = utcSeconds(2026, 12, 29, 22, 1, 0);
    weather.updated = weather.received - 300;
    TEST_ASSERT_TRUE(weather.usable(after(60)));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_times);
    RUN_TEST(test_temperature_steps);
    RUN_TEST(test_commands_change_the_state);
    RUN_TEST(test_song_position);
    RUN_TEST(test_position_follows_small_differences_gently);
    RUN_TEST(test_songs_are_told_apart);
    RUN_TEST(test_current_line);
    RUN_TEST(test_letters_the_fonts_lack);
    RUN_TEST(test_volume);
    RUN_TEST(test_ac_out_of_reach);
    RUN_TEST(test_moods_do_not_repeat);
    RUN_TEST(test_weather_faces);
    RUN_TEST(test_weather_gets_too_old);
    return UNITY_END();
}
