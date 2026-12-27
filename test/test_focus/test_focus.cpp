// Host tests for the focus session, timer and stopwatch: pio test -e native
#include <unity.h>

#include "focus/FocusTimers.h"

namespace {
constexpr uint32_t kMinute = 60000;

FocusTimers started(uint32_t now = 0)
{
    FocusTimers timers;
    timers.update(now);
    return timers;
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_pause_keeps_the_remaining_time()
{
    FocusTimers timers = started();
    timers.toggleSession();
    timers.update(10 * kMinute);
    timers.toggleSession();
    timers.update(50 * kMinute);
    TEST_ASSERT_EQUAL(15 * 60, timers.session().shownSeconds());
    TEST_ASSERT_TRUE(timers.session().state() == ClockState::Paused);
    timers.toggleSession();
    timers.update(51 * kMinute);
    TEST_ASSERT_EQUAL(14 * 60, timers.session().shownSeconds());
    timers.resetSession();
    TEST_ASSERT_EQUAL(25 * 60, timers.session().shownSeconds());
}

void test_long_break_follows_the_fourth_session()
{
    FocusTimers timers = started();
    uint32_t now = 0;
    for (int i = 1; i <= 4; ++i) {
        TEST_ASSERT_EQUAL(i, timers.sessionNumber());
        timers.toggleSession();
        timers.update(now += 25 * kMinute);
        TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::FocusDone);
        TEST_ASSERT_TRUE(timers.phase() == (i == 4 ? FocusPhase::LongBreak : FocusPhase::Break));
        TEST_ASSERT_EQUAL((i == 4 ? 15 : 5) * 60, timers.session().shownSeconds());
        // The break waits for the user
        timers.update(now += 60 * kMinute);
        TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::None);
        timers.toggleSession();
        timers.update(now += 15 * kMinute);
        TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::BreakDone);
        TEST_ASSERT_TRUE(timers.phase() == FocusPhase::Focus);
    }
    TEST_ASSERT_EQUAL(1, timers.sessionNumber());
    TEST_ASSERT_EQUAL(4, timers.completed());
}

void test_everything_runs_at_the_same_time_and_alerts_once()
{
    FocusTimers timers = started();
    timers.toggleSession();
    timers.toggleTimer();
    timers.toggleStopwatch();
    timers.update(30 * kMinute);
    TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::FocusDone);
    TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::TimerDone);
    TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::None);
    TEST_ASSERT_EQUAL(30 * kMinute, timers.stopwatch().elapsed());
    timers.addMinute();
    timers.update(31 * kMinute);
    TEST_ASSERT_TRUE(timers.takeAlert() == FocusAlert::TimerDone);
    TEST_ASSERT_EQUAL(600, timers.timer().shownSeconds());
}

void test_new_lengths_leave_a_running_clock_alone()
{
    FocusTimers timers = started();
    FocusLengths lengths;
    lengths.focusMinutes = 50;
    timers.configure(lengths);
    TEST_ASSERT_EQUAL(50 * 60, timers.session().shownSeconds());
    timers.toggleSession();
    timers.update(kMinute);
    lengths.focusMinutes = 10;
    timers.configure(lengths);
    TEST_ASSERT_EQUAL(49 * 60, timers.session().shownSeconds());
    timers.toggleSession();
    timers.configure(lengths);
    TEST_ASSERT_EQUAL(49 * 60, timers.session().shownSeconds());
    timers.resetSession();
    TEST_ASSERT_EQUAL(10 * 60, timers.session().shownSeconds());
}

void test_skip_and_restart()
{
    FocusTimers timers = started();
    timers.toggleSession();
    timers.update(25 * kMinute);
    timers.toggleSession();
    timers.skipBreak();
    TEST_ASSERT_TRUE(timers.phase() == FocusPhase::Focus);
    TEST_ASSERT_TRUE(timers.session().state() == ClockState::Ready);
    TEST_ASSERT_EQUAL(2, timers.sessionNumber());
    timers.restartRound();
    TEST_ASSERT_EQUAL(1, timers.sessionNumber());
}

void test_clock_wrap_and_stopwatch_limit()
{
    FocusTimers timers = started(UINT32_MAX - 999);
    timers.toggleStopwatch();
    timers.update(1000);  // millis() wrapped around
    TEST_ASSERT_EQUAL(2000, timers.stopwatch().elapsed());
    timers.update(1000 + Stopwatch::kLimitMs);
    TEST_ASSERT_EQUAL(Stopwatch::kLimitMs, timers.stopwatch().elapsed());
    TEST_ASSERT_TRUE(timers.stopwatch().state() == ClockState::Paused);
}

void test_knob_steps()
{
    using namespace focus_steps;
    TEST_ASSERT_EQUAL(30, next(kFocusMinutes, 25, true));
    TEST_ASSERT_EQUAL(15, next(kFocusMinutes, 10, true));
    TEST_ASSERT_EQUAL(10, next(kFocusMinutes, 15, false));
    TEST_ASSERT_EQUAL(9, next(kFocusMinutes, 10, false));
    TEST_ASSERT_EQUAL(1, next(kFocusMinutes, 1, false));
    TEST_ASSERT_EQUAL(120, next(kFocusMinutes, 120, true));
    TEST_ASSERT_EQUAL(630 - 60, next(kTimerSeconds, 600, false));
    TEST_ASSERT_EQUAL(900, next(kTimerSeconds, 600, true));
    TEST_ASSERT_EQUAL(30, next(kTimerSeconds, 30, false));
    TEST_ASSERT_EQUAL(10800, next(kTimerSeconds, 10800, true));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_pause_keeps_the_remaining_time);
    RUN_TEST(test_long_break_follows_the_fourth_session);
    RUN_TEST(test_everything_runs_at_the_same_time_and_alerts_once);
    RUN_TEST(test_new_lengths_leave_a_running_clock_alone);
    RUN_TEST(test_skip_and_restart);
    RUN_TEST(test_clock_wrap_and_stopwatch_limit);
    RUN_TEST(test_knob_steps);
    return UNITY_END();
}
