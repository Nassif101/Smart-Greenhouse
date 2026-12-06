/*
 * startup_stm32h7.c - What happens between power-on and main().
 *
 * When the Cortex-M7 leaves reset it does exactly two things in hardware:
 *   1. loads the initial stack pointer from address 0 of the vector table
 *   2. loads the program counter from address 4 (the Reset_Handler)
 * Everything else - copying initialised variables to RAM, zeroing .bss,
 * running C++ constructors, calling main() - is done in software, here.
 *
 * ST ships an assembly version of this file (startup_stm32h743xx.s). This C
 * version does the same job but is easier to read and step through in a
 * debugger. The symbols _sidata, _sdata, ... come from the linker script
 * (platform/linker/stm32h743zi_flash.ld).
 */
#include <stdint.h>

#include "stm32h7xx.h"
#include "stm32h743_irq_list.h"

/* ---- Symbols provided by the linker script -------------------------- */
extern uint32_t _estack;  /* top of stack (end of DTCM RAM)           */
extern uint32_t _sidata;  /* .data initial values, stored in flash    */
extern uint32_t _sdata;   /* .data start in RAM                       */
extern uint32_t _edata;   /* .data end in RAM                         */
extern uint32_t _sbss;    /* .bss start                               */
extern uint32_t _ebss;    /* .bss end                                 */

extern void SystemInit(void);       /* platform/system/system_stm32h7.c */
extern void __libc_init_array(void); /* newlib: runs constructors        */
extern int main(void);

void Reset_Handler(void);
void Default_Handler(void);

/* ---- Core exception handlers ---------------------------------------- */
/* All are weak aliases of Default_Handler: define a function with the same
 * name anywhere in your code and the linker will use yours instead. */
#define WEAK_ALIAS __attribute__((weak, alias("Default_Handler")))

void NMI_Handler(void) WEAK_ALIAS;
void HardFault_Handler(void) WEAK_ALIAS;
void MemManage_Handler(void) WEAK_ALIAS;
void BusFault_Handler(void) WEAK_ALIAS;
void UsageFault_Handler(void) WEAK_ALIAS;
void SVC_Handler(void) WEAK_ALIAS;
void DebugMon_Handler(void) WEAK_ALIAS;
void PendSV_Handler(void) WEAK_ALIAS;
void SysTick_Handler(void) WEAK_ALIAS;

/* ---- Device interrupt handlers (one weak alias per IRQ) -------------- */
#define DECLARE_WEAK_IRQ(irqn, handler) void handler(void) WEAK_ALIAS;
STM32H743_IRQ_LIST(DECLARE_WEAK_IRQ)

/* ---- The vector table ------------------------------------------------ */
/* Placed in section .isr_vector, which the linker script puts at the very
 * start of flash (0x08000000). Device IRQ n lives at index 16 + n; the
 * designated initialisers use the IRQn values from the CMSIS header, so the
 * positions cannot get out of sync. Unused/reserved slots stay 0. */
typedef void (*vector_t)(void);

#define VECTOR_ENTRY(irqn, handler) [16 + (irqn)] = handler,

__attribute__((section(".isr_vector"), used))
const vector_t g_vector_table[16 + STM32H743_IRQ_COUNT] = {
    [0]  = (vector_t)&_estack, /* initial main stack pointer (MSP) */
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    /* 7..10 reserved */
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    /* 13 reserved */
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    STM32H743_IRQ_LIST(VECTOR_ENTRY)
};

/* ---- Reset handler --------------------------------------------------- */
__attribute__((noreturn)) void Reset_Handler(void)
{
    /* Early hardware setup (FPU, vector table address, errata fixes).
     * NOTE: runs before .data/.bss are initialised - it must not rely on
     * global variables having their initial values yet. */
    SystemInit();

    /* Copy initialised global/static variables from flash to RAM. */
    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }

    /* Zero-initialise global/static variables without an initialiser. */
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0U;
    }

    /* Run static constructors (C++ / __attribute__((constructor))). */
    __libc_init_array();

    (void)main();

    /* main() should never return on a microcontroller. If it does, park. */
    for (;;) {
        __WFI();
    }
}

/* ---- Default handler ------------------------------------------------- */
/* Any interrupt without its own handler ends up here. When debugging, halt
 * the CPU and look at SCB->ICSR & 0x1FF (VECTACTIVE): it is the vector
 * index that fired (subtract 16 to get the IRQn). */
void Default_Handler(void)
{
    volatile uint32_t active_vector = SCB->ICSR & SCB_ICSR_VECTACTIVE_Msk;
    (void)active_vector;
    for (;;) {
    }
}
