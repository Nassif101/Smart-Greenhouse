/*
 * storage.h - Keeps data through a reset (backup registers) or a power cut (flash).
 *
 * Both use the same record of 32 words:
 *
 *     word 0: magic   1: size   2: checksum   3 ...: data
 *
 * Flash can only be erased 128 KB at a time, which takes up to 2.2 s. So each save
 * goes into the next free slot of the last flash sector, and the newest good slot
 * counts. If the power fails during a save, the slot before it is still there.
 *
 * The exception is the save that finds all 1024 slots used and must erase them first.
 * If the power fails during that second or two, the data is lost.
 */
#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define STORAGE_SLOT_WORDS   32U
#define STORAGE_HEADER_WORDS 3U
#define STORAGE_MAX_SIZE     ((STORAGE_SLOT_WORDS - STORAGE_HEADER_WORDS) * 4U)
#define STORAGE_MAGIC        0x47524E31U

typedef enum {
    STORAGE_OK,
    STORAGE_EMPTY,      /* no record at all */
    STORAGE_BAD         /* there is something, but no good record of this size */
} storage_result_t;

/* Flash. Call storage_load once before the first save. A save takes about 1 ms, and
 * up to 2.2 s once every 1024 saves. The watchdog must be fed elsewhere meanwhile. */
storage_result_t storage_load(void *data, size_t size);
bool storage_save(const void *data, size_t size);

/* Backup registers. Writing them costs nothing and does not wear them out. */
bool storage_backup_load(void *data, size_t size);      /* false after a power cut */
void storage_backup_save(const void *data, size_t size);

/* CRC-32, as used by Ethernet and zip: polynomial 0xEDB88320, lowest bit first. */
static inline uint32_t storage_checksum(const void *data, size_t size)
{
    const uint8_t *bytes = data;
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < size; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1U) ? (crc >> 1) ^ 0xEDB88320U : crc >> 1;
        }
    }
    return ~crc;
}

static inline void storage_pack(uint32_t slot[STORAGE_SLOT_WORDS], const void *data, size_t size)
{
    memset(slot, 0, STORAGE_SLOT_WORDS * 4U);
    slot[0] = STORAGE_MAGIC;
    slot[1] = (uint32_t)size;
    slot[2] = storage_checksum(data, size);
    memcpy(&slot[STORAGE_HEADER_WORDS], data, size);
}

/* Copies the data out only if the record is good. */
static inline bool storage_unpack(const uint32_t slot[STORAGE_SLOT_WORDS], void *data, size_t size)
{
    const uint32_t *stored = &slot[STORAGE_HEADER_WORDS];
    if (slot[0] != STORAGE_MAGIC || slot[1] != size || slot[2] != storage_checksum(stored, size)) {
        return false;
    }
    memcpy(data, stored, size);
    return true;
}

#endif /* STORAGE_H */
