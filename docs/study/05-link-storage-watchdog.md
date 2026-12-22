# 5. Link, storage and watchdog

Code: [serial.c](../../firmware/stm32h7_main_controller/Drivers/serial.c), [storage.c](../../firmware/stm32h7_main_controller/Drivers/storage.c), [watchdog.c](../../firmware/stm32h7_main_controller/Drivers/watchdog.c). Test: [test_storage.c](../../firmware/tests/test_storage.c). Bench program: [lesson 12](../../firmware/lessons/12_link_storage_watchdog/main.c).

## What it does

- **Serial** carries text lines to and from the ESP32.
- **Storage** keeps the settings through a power cut, and the state of the pump and faults through a reset.
- **Watchdog** restarts the STM32 if the program hangs.

## The path of one line

1. `serial_write_line` copies the line into the `tx` ring buffer and switches on the transmit interrupt. This takes microseconds.
2. The interrupt runs each time the UART can take another character. It moves one character from the buffer to the `TDR` register, about every 87 µs.
3. When the buffer is empty, the interrupt switches itself off.

Receiving works the other way round: interrupt → `rx` buffer → `serial_read`.

## Things to notice

- **Two kinds of memory.** Backup registers lose their content when the power goes, but can be written as often as you like. Flash keeps its content, but each place can be written only once before the whole 128 KB sector must be erased.
- **A save never overwrites the last one.** Each save uses the next free slot of 128 bytes. If the power fails in the middle, the slot before it is still good. Only after 1024 saves must the sector be erased. That takes one to two seconds, and a power cut in just that moment loses the settings.
- **A checksum decides what is true.** `storage_unpack` accepts a record only if magic number, size and CRC-32 fit. Half a record never does.
- **A damaged line must not look valid.** If the 0 at the end of 600 gets lost, 60 is still a valid number. So the interrupt cuts a line in two wherever a character was lost or damaged.
- **One side per position.** In a ring buffer, only the writer changes `in` and only the reader changes `out`. That is why no lock is needed.
- **Why did it start?** The chip remembers the cause of a reset in `RCC->RSR`. `watchdog_unexpected_reset` turns those flags into one answer.

## In the reference manual (RM0433)

"Embedded flash memory": single write sequence, sector erase sequence, error correction code error. "RTC": backup registers. "Reset and clock control": reset source identification. "Independent watchdog". "USART": the `ISR` and `CR1` registers.

## Try it

Run lesson 12 and press `s` three times. In the debugger, open the memory view at `0x081E0000`. Find the three records, their size and their numbers. What is in the bytes after them, and why?
