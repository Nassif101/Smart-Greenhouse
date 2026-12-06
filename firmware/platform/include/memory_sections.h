/*
 * memory_sections.h - Attributes to place variables in specific RAM regions.
 *
 * By default all variables go to DTCM RAM (fast, but CPU-only).
 * DMA controllers cannot see DTCM, so DMA buffers need one of these:
 *
 *   DMA_BUFFER static uint8_t rx_buf[256];     // AXI SRAM, DMA1/DMA2/MDMA
 *   BDMA_BUFFER static uint16_t adc3_buf[16];  // SRAM4, BDMA
 *
 * These sections are NOLOAD: variables in them are NOT zeroed or initialised
 * by the startup code. Initialise them at runtime if needed.
 */
#ifndef MEMORY_SECTIONS_H
#define MEMORY_SECTIONS_H

#define DMA_BUFFER  __attribute__((section(".axisram"), aligned(32)))
#define BDMA_BUFFER __attribute__((section(".sram4"), aligned(32)))

#endif /* MEMORY_SECTIONS_H */
