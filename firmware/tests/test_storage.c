/*
 * test_storage.c - Damaged records are recognised, and resets are told apart.
 */
#include "storage.h"
#include "test.h"
#include "watchdog.h"

int main(void)
{
    /* The usual check value for CRC-32. */
    CHECK(storage_checksum("123456789", 9) == 0xCBF43926U);

    const int32_t data[5] = {1, -2, 3, 40000, 5};
    int32_t back[5] = {0};
    uint32_t slot[STORAGE_SLOT_WORDS];
    storage_pack(slot, data, sizeof data);
    CHECK(storage_unpack(slot, back, sizeof back));
    CHECK(memcmp(data, back, sizeof data) == 0);

    /* Any single changed bit is noticed, and the target is left alone. */
    size_t used_words = STORAGE_HEADER_WORDS + sizeof data / 4;
    for (size_t bit = 0; bit < used_words * 32; bit++) {
        memset(back, 0, sizeof back);
        slot[bit / 32] ^= 1U << (bit % 32);
        CHECK(!storage_unpack(slot, back, sizeof back) && back[0] == 0);
        slot[bit / 32] ^= 1U << (bit % 32);
    }
    CHECK(storage_unpack(slot, back, sizeof back));

    /* Another size, such as after an update that added a setting. */
    int32_t more[6];
    CHECK(!storage_unpack(slot, more, sizeof more));
    CHECK(!storage_unpack(slot, back, sizeof back - 4));

    /* A power cut can leave only the first part written. The rest is erased flash. */
    for (size_t words = 0; words < used_words; words += 8) {
        uint32_t half[STORAGE_SLOT_WORDS];
        memset(half, 0xFF, sizeof half);
        memcpy(half, slot, words * 4);
        CHECK(!storage_unpack(half, back, sizeof back));
    }
    uint32_t zeros[STORAGE_SLOT_WORDS] = {0};
    CHECK(!storage_unpack(zeros, back, sizeof back));

    /* The largest data that fits. */
    uint8_t big[STORAGE_MAX_SIZE], big_back[STORAGE_MAX_SIZE];
    memset(big, 0xA5, sizeof big);
    storage_pack(slot, big, sizeof big);
    CHECK(storage_unpack(slot, big_back, sizeof big_back));
    CHECK(memcmp(big, big_back, sizeof big) == 0);

    /*                     watchdog brownout power_on backup_ok */
    CHECK(reset_unexpected(true,  false, false, true));     /* watchdog */
    CHECK(reset_unexpected(true,  false, false, false));
    CHECK(reset_unexpected(false, true,  false, true));     /* supply dip, brown-out enabled */
    CHECK(reset_unexpected(false, true,  true,  true));     /* so short that the backup survived */
    CHECK(!reset_unexpected(false, true, true,  false));    /* power was really off */
    CHECK(!reset_unexpected(false, false, false, true));    /* reset button, debugger */

    TEST_END();
}
