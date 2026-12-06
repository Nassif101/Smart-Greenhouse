/*
 * system_stm32h7.c - Minimal CMSIS "system" layer for the STM32H743.
 *
 * CMSIS expects every device to provide:
 *   - SystemInit()            called by Reset_Handler before main()
 *   - SystemCoreClock         the CPU clock in Hz
 *   - SystemCoreClockUpdate() recompute SystemCoreClock from RCC registers
 *
 * ST's HAL additionally needs SystemD2Clock (= HCLK, the AHB clock) and
 * D1CorePrescTable, so they are provided here as well. This keeps one
 * system file for bare-metal, LL and HAL builds.
 *
 * After reset the chip runs from the 64 MHz HSI oscillator with all bus
 * prescalers at /1. We deliberately do NOT change clocks here: the clock
 * tree is set up explicitly by the application (see lesson 03 and
 * platform/board/board_clock.c) so you can see exactly how it is done.
 */
#include <stdint.h>

#include "stm32h7xx.h"

#ifndef HSE_VALUE
#define HSE_VALUE 8000000UL /* Nucleo-H743ZI2: 8 MHz MCO from the ST-LINK */
#endif
#define HSI_VALUE_HZ 64000000UL
#define CSI_VALUE_HZ 4000000UL

/* Variables live in .data, so they only hold these values AFTER the
 * startup code has copied .data - i.e. not inside SystemInit(). */
uint32_t SystemCoreClock = HSI_VALUE_HZ; /* CPU clock (sys_ck / D1CPRE)   */
uint32_t SystemD2Clock   = HSI_VALUE_HZ; /* HCLK (AXI/AHB) clock          */

/* Shift amounts for the D1CPRE / HPRE / PPRE prescaler encodings. */
const uint8_t D1CorePrescTable[16] = {0, 0, 0, 0, 1, 2, 3, 4, 1, 2, 3, 4, 6, 7, 8, 9};

extern uint32_t _sisr_vector; /* linker script: start of .isr_vector */

void SystemInit(void)
{
    /* 1. Give the CPU access to the FPU (coprocessors CP10 and CP11).
     *    Without this, the first floating-point instruction would fault. */
    SCB->CPACR |= (3UL << (10U * 2U)) | (3UL << (11U * 2U));
    __DSB();
    __ISB();

    /* 2. Errata workaround for silicon revision Y (ES0392 2.2.9):
     *    reduce AXI SRAM read issuing capability to avoid data corruption.
     *    Harmless no-op on revision V and later. */
    if ((DBGMCU->IDCODE & 0xFFFF0000U) < 0x20000000U) {
        *((volatile uint32_t *)0x51008108U) = 0x00000001U;
    }

    /* 3. FMC bank 1 is enabled after reset; speculative CPU reads into its
     *    address range can stall the bus. Disable it (same as ST's code). */
    if ((RCC->AHB3ENR & RCC_AHB3ENR_FMCEN) == 0U) {
        RCC->AHB3ENR |= RCC_AHB3ENR_FMCEN;
        (void)RCC->AHB3ENR;
        FMC_Bank1_R->BTCR[0] = 0x000030D2U;
        RCC->AHB3ENR &= ~RCC_AHB3ENR_FMCEN;
    }

    /* 4. Tell the CPU where the vector table is (start of flash). */
    SCB->VTOR = (uint32_t)&_sisr_vector;
    __DSB();
}

/* Recompute SystemCoreClock / SystemD2Clock from the RCC registers. Call it
 * after changing the clock configuration. */
void SystemCoreClockUpdate(void)
{
    uint32_t sysclk;

    switch (RCC->CFGR & RCC_CFGR_SWS) {
    case RCC_CFGR_SWS_CSI:
        sysclk = CSI_VALUE_HZ;
        break;
    case RCC_CFGR_SWS_HSE:
        sysclk = HSE_VALUE;
        break;
    case RCC_CFGR_SWS_PLL1: {
        uint32_t src;
        switch (RCC->PLLCKSELR & RCC_PLLCKSELR_PLLSRC) {
        case RCC_PLLCKSELR_PLLSRC_CSI: src = CSI_VALUE_HZ; break;
        case RCC_PLLCKSELR_PLLSRC_HSE: src = HSE_VALUE; break;
        case RCC_PLLCKSELR_PLLSRC_HSI:
        default:
            src = HSI_VALUE_HZ >> ((RCC->CR & RCC_CR_HSIDIV) >> RCC_CR_HSIDIV_Pos);
            break;
        }
        uint32_t m = (RCC->PLLCKSELR & RCC_PLLCKSELR_DIVM1) >> RCC_PLLCKSELR_DIVM1_Pos;
        uint32_t n = ((RCC->PLL1DIVR & RCC_PLL1DIVR_N1) >> RCC_PLL1DIVR_N1_Pos) + 1U;
        uint32_t p = ((RCC->PLL1DIVR & RCC_PLL1DIVR_P1) >> RCC_PLL1DIVR_P1_Pos) + 1U;
        uint32_t frac = 0U;
        if ((RCC->PLLCFGR & RCC_PLLCFGR_PLL1FRACEN) != 0U) {
            frac = (RCC->PLL1FRACR & RCC_PLL1FRACR_FRACN1) >> RCC_PLL1FRACR_FRACN1_Pos;
        }
        if (m == 0U) {
            sysclk = 0U; /* PLL disabled / misconfigured */
        } else {
            /* f = src / M * (N + FRACN/8192) / P, in 64-bit to avoid overflow */
            uint64_t vco_x8192 = ((uint64_t)src * ((uint64_t)n * 8192U + frac)) / m;
            sysclk = (uint32_t)(vco_x8192 / (8192U * p));
        }
        break;
    }
    case RCC_CFGR_SWS_HSI:
    default:
        sysclk = HSI_VALUE_HZ >> ((RCC->CR & RCC_CR_HSIDIV) >> RCC_CR_HSIDIV_Pos);
        break;
    }

    uint32_t d1cpre = (RCC->D1CFGR & RCC_D1CFGR_D1CPRE) >> RCC_D1CFGR_D1CPRE_Pos;
    uint32_t hpre   = (RCC->D1CFGR & RCC_D1CFGR_HPRE) >> RCC_D1CFGR_HPRE_Pos;

    SystemCoreClock = sysclk >> D1CorePrescTable[d1cpre];
    SystemD2Clock   = SystemCoreClock >> D1CorePrescTable[hpre];
}
