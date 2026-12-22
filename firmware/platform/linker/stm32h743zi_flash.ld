/*
 * stm32h743zi_flash.ld - Linker script for STM32H743ZI (2 MB flash, 1 MB RAM)
 *
 * A linker script answers two questions:
 *   1. MEMORY:   what memories exist and where are they?
 *   2. SECTIONS: which pieces of the program go into which memory?
 *
 * STM32H743 memory map (RM0433, section 2.3):
 *
 *   0x0000_0000  ITCM RAM    64 KB  CPU-only, zero wait state, for code
 *   0x0800_0000  FLASH     2048 KB  two banks of 1 MB; the last 128 KB hold the
 *                                   saved settings (Drivers/storage.c), not code
 *   0x2000_0000  DTCM RAM   128 KB  CPU-only, zero wait state, for data/stack
 *   0x2400_0000  AXI SRAM   512 KB  D1 domain, reachable by all DMAs
 *   0x3000_0000  SRAM1/2/3  288 KB  D2 domain (clocks must be enabled first)
 *   0x3800_0000  SRAM4       64 KB  D3 domain, reachable by BDMA
 *
 * Placement strategy (simple and fast to start with):
 *   - code + constants            -> FLASH
 *   - .data, .bss, heap, stack    -> DTCM (fastest RAM for the CPU)
 *   - DMA buffers                 -> AXI SRAM, opt-in with DMA_BUFFER (see
 *                                    platform/include/memory_sections.h)
 *
 * IMPORTANT: the general-purpose DMA1/DMA2 controllers CANNOT access DTCM.
 * Any buffer used with DMA must be placed in AXI SRAM (or SRAM1-3).
 */

ENTRY(Reset_Handler)

MEMORY
{
  ITCMRAM (xrw) : ORIGIN = 0x00000000, LENGTH = 64K
  FLASH   (rx)  : ORIGIN = 0x08000000, LENGTH = 1920K
  DTCMRAM (rw)  : ORIGIN = 0x20000000, LENGTH = 128K
  AXISRAM (rw)  : ORIGIN = 0x24000000, LENGTH = 512K
  SRAM123 (rw)  : ORIGIN = 0x30000000, LENGTH = 288K
  SRAM4   (rw)  : ORIGIN = 0x38000000, LENGTH = 64K
}

/* Initial stack pointer: the top of DTCM (the stack grows downwards). */
_estack = ORIGIN(DTCMRAM) + LENGTH(DTCMRAM);

/* Minimum sizes reserved for the main stack and the newlib heap (malloc).
 * The link fails if they do not fit. With FreeRTOS, each task has its own
 * stack inside the FreeRTOS heap; this main stack is then only used by
 * main() before the scheduler starts and by interrupt handlers. */
_Min_Stack_Size = 0x2000;  /* 8 KB */
_Min_Heap_Size  = 0x1000;  /* 4 KB */

SECTIONS
{
  /* Vector table: MUST be first in flash - the CPU reads SP and PC from
   * 0x08000000 and 0x08000004 at reset. */
  .isr_vector :
  {
    . = ALIGN(4);
    _sisr_vector = .;
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  /* Program code */
  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.glue_7)         /* ARM/Thumb interworking glue */
    *(.glue_7t)
    *(.eh_frame)
    KEEP (*(.init))
    KEEP (*(.fini))
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  /* Read-only data: const variables, string literals */
  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
  } >FLASH

  /* Exception unwinding tables (C++ / backtraces) */
  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM.exidx :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  /* Constructor / destructor tables, used by __libc_init_array(). READONLY, because
   * they stay in flash. Otherwise the linker warns that code can be overwritten. */
  .preinit_array (READONLY) :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH
  .init_array (READONLY) :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH
  .fini_array (READONLY) :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH

  /* Initialised variables. They LIVE in RAM (VMA) but their initial values
   * are STORED in flash (LMA, "AT> FLASH"). Reset_Handler copies them. */
  _sidata = LOADADDR(.data);
  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } >DTCMRAM AT> FLASH

  /* Zero-initialised variables. Take no space in flash; Reset_Handler
   * clears this range to 0. */
  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >DTCMRAM

  /* Space check for heap + stack: newlib's heap starts at 'end' and grows
   * up towards the stack, which grows down from _estack. */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >DTCMRAM

  /* Buffers that DMA must reach. Not initialised by startup code. */
  .axisram (NOLOAD) :
  {
    . = ALIGN(32);     /* cache-line aligned, matters once D-cache is on */
    *(.axisram)
    *(.axisram*)
    . = ALIGN(32);
  } >AXISRAM

  /* Buffers for the BDMA (e.g. SPI6, LPUART1, ADC3) which only reaches SRAM4. */
  .sram4 (NOLOAD) :
  {
    . = ALIGN(32);
    *(.sram4)
    *(.sram4*)
    . = ALIGN(32);
  } >SRAM4

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
