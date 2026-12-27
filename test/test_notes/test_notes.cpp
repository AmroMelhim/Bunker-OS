// Host tests for note storage: pio test -e native
#include <unity.h>

#include "notes/NoteStore.h"

namespace {
int16_t memory[1000];

// Records a segment in which every sample has the same value.
bool record(NoteStore& store, int16_t value, uint32_t samples)
{
    if (samples > store.freeSamples()) {
        return false;
    }
    for (uint32_t i = 0; i < samples; ++i) {
        store.freeSpace()[i] = value;
    }
    return store.addSegment(samples);
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_segments_join_into_one_note()
{
    NoteStore store;
    store.begin(memory, 1000);
    TEST_ASSERT_EQUAL(0, store.saveDraft());
    TEST_ASSERT_TRUE(record(store, 1, 100));
    TEST_ASSERT_TRUE(record(store, 2, 50));
    TEST_ASSERT_EQUAL(150, store.draft().samples);
    TEST_ASSERT_EQUAL(2, store.segmentAudio(store.draft(), 1)[0]);
    const uint16_t id = store.saveDraft();
    TEST_ASSERT_FALSE(store.hasDraft());
    TEST_ASSERT_EQUAL(150, store.find(id)->samples);
    TEST_ASSERT_EQUAL(1, store.audio(*store.find(id))[99]);
    TEST_ASSERT_EQUAL(2, store.audio(*store.find(id))[100]);
}

void test_discard_frees_only_the_draft()
{
    NoteStore store;
    store.begin(memory, 1000);
    record(store, 1, 100);
    store.saveDraft();
    record(store, 2, 300);
    TEST_ASSERT_EQUAL(600, store.freeSamples());
    store.discardDraft();
    TEST_ASSERT_EQUAL(900, store.freeSamples());
    TEST_ASSERT_EQUAL(1, store.count());
}

void test_removing_a_note_keeps_the_others_and_the_draft()
{
    NoteStore store;
    store.begin(memory, 1000);
    record(store, 1, 100);
    const uint16_t first = store.saveDraft();
    record(store, 2, 200);
    const uint16_t second = store.saveDraft();
    record(store, 3, 300);
    const uint16_t third = store.saveDraft();
    record(store, 4, 50);
    store.remove(second);
    store.remove(second);  // Already gone
    TEST_ASSERT_EQUAL(2, store.count());
    TEST_ASSERT_NULL(store.find(second));
    TEST_ASSERT_EQUAL(1, store.audio(*store.find(first))[99]);
    TEST_ASSERT_EQUAL(3, store.audio(*store.find(third))[0]);
    TEST_ASSERT_EQUAL(3, store.audio(*store.find(third))[299]);
    TEST_ASSERT_EQUAL(4, store.segmentAudio(store.draft(), 0)[49]);
    TEST_ASSERT_EQUAL(550, store.freeSamples());
}

void test_full_memory_and_lists_are_refused()
{
    NoteStore store;
    store.begin(memory, 1000);
    TEST_ASSERT_FALSE(store.addSegment(1001));
    TEST_ASSERT_TRUE(record(store, 1, 1000));
    TEST_ASSERT_EQUAL(0, store.freeSamples());
    TEST_ASSERT_FALSE(store.addSegment(1));
    store.discardDraft();
    for (int i = 0; i < Note::kMaxSegments; ++i) {
        TEST_ASSERT_TRUE(record(store, 1, 1));
    }
    TEST_ASSERT_FALSE(store.canAddSegment());
    TEST_ASSERT_FALSE(record(store, 1, 1));
    store.discardDraft();
    for (int i = 0; i < NoteStore::kMaxNotes; ++i) {
        record(store, 1, 1);
        TEST_ASSERT_NOT_EQUAL(0, store.saveDraft());
    }
    record(store, 1, 1);
    TEST_ASSERT_EQUAL(0, store.saveDraft());
    TEST_ASSERT_TRUE(store.hasDraft());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_segments_join_into_one_note);
    RUN_TEST(test_discard_frees_only_the_draft);
    RUN_TEST(test_removing_a_note_keeps_the_others_and_the_draft);
    RUN_TEST(test_full_memory_and_lists_are_refused);
    return UNITY_END();
}
