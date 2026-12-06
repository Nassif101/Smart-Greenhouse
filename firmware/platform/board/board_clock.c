/*
 * board_clock.c - Register-level 400 MHz clock tree setup for NUCLEO-H743ZI2.
 *
 * Clock path:
 *   ST-LINK 8 MHz MCO (HSE bypass)
 *     -> /2 (DIVM1=2)       = 4 MHz PLL1 reference
 *     -> *200 (DIVN1=200)   = 800 MHz VCO
 *     -> /2 (DIVP1=2)       = 400 MHz SYSCLK (CPU)
 *     -> /2 (HPRE=2)        = 200 MHz HCLK (AXI, AHB1..4)
 *     -> /2 (D1/D2/D3 PPRE) = 100 MHz APB1..4
 */
#include "board_clock.h"

#include "stm32h7xx.h"

void board_clock_init_400mhz(void)
{
    /* 1. Power supply: NUCLEO-H743ZI2 uses the internal LDO. Lock supply
     *    configuration and wait until the voltage level is valid. */
    PWR->CR3 = (PWR->CR3 & ~PWR_CR3_SCUEN) | PWR_CR3_LDOEN;
    while ((PWR->CSR1 & PWR_CSR1_ACTVOSRDY) == 0U) {
    }

    /* 2. Select Voltage Scaling 1 (VOS1 = 0b11, required for 400 MHz). */
    PWR->D3CR = (PWR->D3CR & ~PWR_D3CR_VOS) | (3UL << PWR_D3CR_VOS_Pos);
    while ((PWR->D3CR & PWR_D3CR_VOSRDY) == 0U) {
    }

    /* 3. Enable HSE in bypass mode (NUCLEO-H743ZI2 receives an 8 MHz square
     *    wave from the ST-LINK/V3 MCO pin on PH0). */
    RCC->CR |= RCC_CR_HSEBYP;
    RCC->CR |= RCC_CR_HSEON;
    while ((RCC->CR & RCC_CR_HSERDY) == 0U) {
    }

    /* 4. Configure PLL1: 8 MHz / 2 * 200 / 2 = 400 MHz.
     *    DIVM1 = 2   -> ref = 4 MHz (range 4..8 MHz => PLL1RGE = 0b10)
     *    DIVN1 = 200 -> VCO = 800 MHz (wide range 192..836 MHz => VCOSEL = 0)
     *    DIVP1 = 2   -> 400 MHz, DIVQ1 = 8 -> 100 MHz, DIVR1 = 8 -> 100 MHz */
    RCC->CR &= ~RCC_CR_PLL1ON;
    while ((RCC->CR & RCC_CR_PLL1RDY) != 0U) {
    }

    RCC->PLLCKSELR = (RCC->PLLCKSELR & ~(RCC_PLLCKSELR_PLLSRC | RCC_PLLCKSELR_DIVM1)) |
                     RCC_PLLCKSELR_PLLSRC_HSE |
                     (2UL << RCC_PLLCKSELR_DIVM1_Pos);

    RCC->PLLCFGR = (RCC->PLLCFGR & ~(RCC_PLLCFGR_PLL1RGE |
                                     RCC_PLLCFGR_PLL1VCOSEL |
                                     RCC_PLLCFGR_PLL1FRACEN)) |
                   RCC_PLLCFGR_PLL1RGE_2 |
                   RCC_PLLCFGR_DIVP1EN |
                   RCC_PLLCFGR_DIVQ1EN |
                   RCC_PLLCFGR_DIVR1EN;

    RCC->PLL1DIVR = ((200UL - 1UL) << RCC_PLL1DIVR_N1_Pos) |
                    ((2UL   - 1UL) << RCC_PLL1DIVR_P1_Pos) |
                    ((8UL   - 1UL) << RCC_PLL1DIVR_Q1_Pos) |
                    ((8UL   - 1UL) << RCC_PLL1DIVR_R1_Pos);

    RCC->CR |= RCC_CR_PLL1ON;
    while ((RCC->CR & RCC_CR_PLL1RDY) == 0U) {
    }

    /* 5. Increase Flash latency BEFORE speeding up the bus!
     *    At VOS1 and 200 MHz AXI clock: 2 wait states, WRHIGHFREQ = 2 (0b10). */
    FLASH->ACR = (FLASH->ACR & ~(FLASH_ACR_LATENCY | FLASH_ACR_WRHIGHFREQ)) |
                 FLASH_ACR_LATENCY_2WS |
                 FLASH_ACR_WRHIGHFREQ_1;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_2WS) {
    }

    /* 6. Set bus prescalers BEFORE switching SYSCLK to PLL1:
     *    D1CPRE = /1 (400 MHz CPU), HPRE = /2 (200 MHz AXI/AHB),
     *    APB1/2/3/4 = /2 (100 MHz). */
    RCC->D1CFGR = RCC_D1CFGR_D1CPRE_DIV1 |
                  RCC_D1CFGR_HPRE_DIV2 |
                  RCC_D1CFGR_D1PPRE_DIV2;
    RCC->D2CFGR = RCC_D2CFGR_D2PPRE1_DIV2 |
                  RCC_D2CFGR_D2PPRE2_DIV2;
    RCC->D3CFGR = RCC_D3CFGR_D3PPRE_DIV2;

    /* 7. Switch SYSCLK to PLL1 and wait for hardware confirmation. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL1;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL1) {
    }

    /* 8. Update CMSIS SystemCoreClock (400 MHz) and SystemD2Clock (200 MHz). */
    SystemCoreClockUpdate();
}

uint32_t board_clock_get_pclk1_hz(void)
{
    uint32_t ppre1 = (RCC->D2CFGR & RCC_D2CFGR_D2PPRE1) >> RCC_D2CFGR_D2PPRE1_Pos;
    return SystemD2Clock >> D1CorePrescTable[ppre1];
}
