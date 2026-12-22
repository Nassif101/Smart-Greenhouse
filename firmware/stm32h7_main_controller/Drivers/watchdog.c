/*
 * watchdog.c - The independent watchdog, IWDG1. It has its own 32 kHz clock (LSI), so
 * it still works when the main clock stops.
 */
#include "watchdog.h"

#include "stm32h7xx.h"

/* RM0433, "Configuring the IWDG when the window option is disabled". */
void watchdog_start(void)
{
    DBGMCU->APB4FZ1 |= DBGMCU_APB4FZ1_DBG_IWDG1;    /* pause while debugging */

    IWDG1->KR = 0xCCCCU;            /* start */
    IWDG1->KR = 0x5555U;            /* allow changes */
    IWDG1->PR = 2U;                 /* 32 kHz / 16 = 2000 counts per second */
    IWDG1->RLR = 4000U - 1U;        /* 2 s */
    while (IWDG1->SR != 0U) {       /* until both values have arrived */
    }
    watchdog_feed();
}

void watchdog_feed(void)
{
    IWDG1->KR = 0xAAAAU;
}

/* RM0433, "Reset source identification". */
bool watchdog_unexpected_reset(bool backup_ok)
{
    uint32_t flags = RCC->RSR;
    RCC->RSR |= RCC_RSR_RMVF;       /* clear them, or they would add up */
    return reset_unexpected((flags & RCC_RSR_IWDG1RSTF) != 0U, (flags & RCC_RSR_BORRSTF) != 0U,
                            (flags & RCC_RSR_PORRSTF) != 0U, backup_ok);
}
