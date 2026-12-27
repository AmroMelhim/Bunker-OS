#include <unity.h>

#include "core/ButtonLogic.h"
#include "core/EncoderDecoder.h"

void setUp() {}
void tearDown() {}

namespace {

// Runs the button for a while at the 5 ms poll rate and counts each kind of event.
struct ButtonRun {
    ButtonLogic logic{25, 700};
    uint32_t now = 0;
    int counts[5] = {};

    ButtonRun() { hold(false, 50); }
    void hold(bool down, uint32_t ms)
    {
        for (uint32_t end = now + ms; now < end; now += 5) {
            ++counts[logic.update(down, now)];
        }
    }
};

int feed(EncoderDecoder& decoder, const char* states)
{
    // Each pair of characters is one A,B reading, for example "01 11"
    int total = 0;
    for (; *states != '\0'; states += states[2] == ' ' ? 3 : 2) {
        total += decoder.update(states[0] == '1', states[1] == '1');
    }
    return total;
}

EncoderDecoder atRest()
{
    EncoderDecoder decoder;
    decoder.reset(true, true);
    return decoder;
}

}  // namespace

void test_short_press()
{
    ButtonRun run;
    run.hold(true, 200);
    run.hold(false, 100);
    TEST_ASSERT_EQUAL(1, run.counts[ButtonLogic::kDown]);
    TEST_ASSERT_EQUAL(1, run.counts[ButtonLogic::kShortPress]);
    TEST_ASSERT_EQUAL(0, run.counts[ButtonLogic::kLongPress]);
}

void test_long_press_is_not_also_a_short_press()
{
    ButtonRun run;
    run.hold(true, 1500);
    TEST_ASSERT_EQUAL(1, run.counts[ButtonLogic::kLongPress]);
    run.hold(false, 100);
    TEST_ASSERT_EQUAL(0, run.counts[ButtonLogic::kShortPress]);
    TEST_ASSERT_EQUAL(1, run.counts[ButtonLogic::kUp]);
}

void test_button_bounce_is_ignored()
{
    ButtonRun run;
    for (int i = 0; i < 6; ++i) {
        run.hold(true, 10);
        run.hold(false, 10);
    }
    TEST_ASSERT_EQUAL(0, run.counts[ButtonLogic::kDown]);
}

void test_button_held_at_boot_is_ignored()
{
    ButtonLogic logic(25, 700);
    for (uint32_t now = 0; now < 2000; now += 5) {
        TEST_ASSERT_EQUAL(ButtonLogic::kNone, logic.update(now < 1000, now));
    }
}

void test_encoder_directions()
{
    EncoderDecoder decoder = atRest();
    TEST_ASSERT_EQUAL(1, feed(decoder, "01 00 10 11"));
    TEST_ASSERT_EQUAL(-1, feed(decoder, "10 00 01 11"));
    TEST_ASSERT_EQUAL(2, feed(decoder, "01 00 10 11 01 00 10 11"));
}

void test_encoder_bounce_adds_no_steps()
{
    EncoderDecoder decoder = atRest();
    TEST_ASSERT_EQUAL(1, feed(decoder, "01 11 01 11 01 00 01 00 10 00 10 00 10 11 10 11"));
    TEST_ASSERT_EQUAL(-1, feed(decoder, "10 11 10 00 10 00 10 00 01 11 01 11 01 11"));
}

void test_encoder_turn_that_goes_back_adds_no_step()
{
    EncoderDecoder decoder = atRest();
    TEST_ASSERT_EQUAL(0, feed(decoder, "01 00 01 11"));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_short_press);
    RUN_TEST(test_long_press_is_not_also_a_short_press);
    RUN_TEST(test_button_bounce_is_ignored);
    RUN_TEST(test_button_held_at_boot_is_ignored);
    RUN_TEST(test_encoder_directions);
    RUN_TEST(test_encoder_bounce_adds_no_steps);
    RUN_TEST(test_encoder_turn_that_goes_back_adds_no_step);
    return UNITY_END();
}
