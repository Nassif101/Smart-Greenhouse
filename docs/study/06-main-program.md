# 6. Main program

Code: [main.c](../../firmware/stm32h7_main_controller/Core/main.c). Read the drawing at the top of the file first.

## What it does

It starts everything in a safe order. Then three FreeRTOS tasks connect the drivers to the control rules. No decision is made here: `main.c` only moves data.

## The path of "pump on for 5 s"

1. The ESP32 sends `{"type":"command","id":7,"target":"pump1","state":"on","duration_s":5}`. For each character, the UART interrupt in `serial.c` puts it into a ring buffer.
2. Within 20 ms, `link_task` takes the characters out. `line_feed` collects them into a line and `messages_parse` turns the line into a `command_t`. It goes into `commands_queue`.
3. Within another 20 ms, `control_task` takes it out. `control_command` checks the mode, the faults and the pump's rest time. It accepts, and the answer goes into `answers_queue`.
4. In the same round, `control_step` decides that the pump is on. `save_backup` writes that down, and `outputs_pump` sets pin PD13.
5. `link_task` sends the answer (`ack`) and, because the report has changed, `"state":"on"`.
6. After 5 s, `control_step` decides that the pump is off.

## Things to notice

- **Three tasks because of waiting.** Reading a sensor takes 10 ms or more, and erasing flash up to 2.2 s. Neither may delay the pump's off switch. So `control_task` has the highest priority and never waits for anything slow. Only commands, including `stop`, may wait that long, in the one save out of 1024 that erases.
- **No shared variables.** Data passes between tasks only through queues. FreeRTOS copies it, so no task ever sees a half-written report. Two numbers are the exception, `sensors_alive` and `link_alive`. A single 32-bit number is always written in one piece.
- **Two kinds of queue.** Commands and answers must all arrive, so they wait in line. Of readings and reports only the newest matters, so those queues have one place that is overwritten.
- **The watchdog watches all three tasks.** Only `control_task` feeds it, and only if the other two have finished a round within 5 s.
- **The order of the start.** Outputs off comes before anything that could fail. The backup is read before the reset cause, because a supply dip can only be recognised with it.
- **A crash ends in `give_up`.** Outputs off, then wait for the watchdog. If the program only hangs, the outputs stay as they are until the watchdog restarts the STM32, up to 2 s.

## In the manuals

FreeRTOS: `xQueueOverwrite`, `xQueuePeek`, `vTaskDelayUntil`. ARM Cortex-M7: "HardFault".

## Try it

Run the greenhouse in the emulator (see the [firmware README](../../firmware/README.md#the-greenhouse-in-the-emulator)). Send the pump command above without switching to manual mode first. Then do it right. Use a new `id` each time, because a repeated one only gets its old answer. Then empty the tank while the pump runs. How long does the pump go on, and which number in `control.c` says so?
