/*
 * storage.c - The last sector of flash bank 2, and the RTC's backup registers.
 *
 * The program runs from bank 1, so it carries on while bank 2 is being written.
 * The linker script ends before this sector, so no code can end up in it.
 */
#include "storage.h"

#include "stm32h7xx.h"

#define SECTOR_START  0x081E0000UL
#define SECTOR_NUMBER 7U
#define SLOT_COUNT    1024          /* 128 KB in pieces of 128 bytes */

static int next_slot = 0;

static volatile uint32_t *slot_address(int slot)
{
    return (volatile uint32_t *)(SECTOR_START + (uint32_t)slot * STORAGE_SLOT_WORDS * 4U);
}

/* A power cut during a write can leave a slot whose error correction code does not
 * fit. Reading it causes a bus fault, which would crash the program at every start.
 * So for a moment, faults are ignored, and the flash's error flag is checked instead.
 *
 * RM0433, "Error correction code error (SNECCERR/DBECCERR)". ARM: FAULTMASK, BFHFNMIGN.
 * The data cache is off in this project. With it on, invalidate the slot here first. */
static bool read_slot(int slot, uint32_t words[STORAGE_SLOT_WORDS])
{
    const volatile uint32_t *flash = slot_address(slot);

    FLASH->CCR2 = FLASH_CCR_CLR_DBECCERR;
    __set_FAULTMASK(1U);
    SCB->CCR |= SCB_CCR_BFHFNMIGN_Msk;
    __DSB();
    __ISB();
    for (uint32_t i = 0U; i < STORAGE_SLOT_WORDS; i++) {
        words[i] = flash[i];
    }
    __DSB();
    SCB->CCR &= ~SCB_CCR_BFHFNMIGN_Msk;
    __set_FAULTMASK(0U);

    return (FLASH->SR2 & FLASH_SR_DBECCERR) == 0U;
}

static void wait_for_flash(void)
{
    while ((FLASH->SR2 & (FLASH_SR_BSY | FLASH_SR_QW)) != 0U) {
    }
}

/* RM0433, "Flash sector erase sequence". About 1.1 s, at most 2.2 s (datasheet). */
static void erase_sector(void)
{
    FLASH->CR2 = FLASH_CR_PSIZE_1 | FLASH_CR_SER | (SECTOR_NUMBER << FLASH_CR_SNB_Pos);
    FLASH->CR2 |= FLASH_CR_START;
    __DSB();
    wait_for_flash();
}

/* RM0433, "Single write sequence". Flash is written 8 words (256 bits) at a time. */
static void write_slot(int slot, const uint32_t words[STORAGE_SLOT_WORDS])
{
    volatile uint32_t *flash = slot_address(slot);

    FLASH->CR2 = FLASH_CR_PSIZE_1 | FLASH_CR_PG;    /* PSIZE: 32 bits in parallel */
    __DSB();                            /* PG must be on before the first word arrives */
    for (uint32_t i = 0U; i < STORAGE_SLOT_WORDS; i++) {
        flash[i] = words[i];
        if (i % 8U == 7U) {
            __DSB();
            wait_for_flash();
        }
    }
}

storage_result_t storage_load(void *data, size_t size)
{
    storage_result_t result = STORAGE_EMPTY;
    uint32_t words[STORAGE_SLOT_WORDS];

    next_slot = 0;
    for (int slot = 0; slot < SLOT_COUNT; slot++) {
        bool readable = read_slot(slot, words);
        bool erased = readable;
        for (uint32_t i = 0U; i < STORAGE_SLOT_WORDS; i++) {
            erased = erased && words[i] == 0xFFFFFFFFU;
        }
        if (erased) {
            continue;
        }
        next_slot = slot + 1;
        if (readable && storage_unpack(words, data, size)) {
            result = STORAGE_OK;        /* a later good slot replaces this one */
        } else if (result == STORAGE_EMPTY) {
            result = STORAGE_BAD;
        }
    }
    return result;
}

bool storage_save(const void *data, size_t size)
{
    uint32_t words[STORAGE_SLOT_WORDS];
    uint32_t check[STORAGE_SLOT_WORDS];
    bool ok = false;

    storage_pack(words, data, size);

    if ((FLASH->CR2 & FLASH_CR_LOCK) != 0U) {
        FLASH->KEYR2 = 0x45670123U;     /* RM0433, "FLASH configuration protection" */
        FLASH->KEYR2 = 0xCDEF89ABU;
    }

    /* If a slot turns out to be damaged, try the one after it. */
    for (int attempt = 0; attempt < 3 && !ok; attempt++) {
        FLASH->CCR2 = FLASH->SR2;       /* each clear bit has the place of its error flag */
        if (next_slot == SLOT_COUNT) {
            erase_sector();
            next_slot = 0;
        }
        write_slot(next_slot, words);
        ok = read_slot(next_slot, check) && memcmp(words, check, sizeof words) == 0;
        next_slot++;
    }
    FLASH->CR2 = FLASH_CR_LOCK;
    return ok;
}

/* ---- Backup registers: RM0433, "RTC backup registers (RTC_BKPxR)" ---- */

static volatile uint32_t *backup_registers(void)
{
    RCC->APB4ENR |= RCC_APB4ENR_RTCAPBEN;
    PWR->CR1 |= PWR_CR1_DBP;            /* they are write-protected after a reset */
    (void)PWR->CR1;
    return &RTC->BKP0R;                 /* 32 registers in a row */
}

bool storage_backup_load(void *data, size_t size)
{
    volatile uint32_t *backup = backup_registers();
    uint32_t words[STORAGE_SLOT_WORDS];
    for (uint32_t i = 0U; i < STORAGE_SLOT_WORDS; i++) {
        words[i] = backup[i];
    }
    return storage_unpack(words, data, size);
}

void storage_backup_save(const void *data, size_t size)
{
    volatile uint32_t *backup = backup_registers();
    uint32_t words[STORAGE_SLOT_WORDS];
    storage_pack(words, data, size);
    for (uint32_t i = 0U; i < STORAGE_SLOT_WORDS; i++) {
        backup[i] = words[i];
    }
}
