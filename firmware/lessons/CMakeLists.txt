# Numbered STM32H743ZI lessons (bare metal -> LL/HAL -> FreeRTOS)

stm32h7_add_executable(lesson_01_blinky_baremetal
    SOURCES 01_blinky_baremetal/main.c
)

stm32h7_add_executable(lesson_02_systick_button_exti
    SOURCES 02_systick_button_exti/main.c
    LIBS    stm32h7_time
)

stm32h7_add_executable(lesson_03_clocks_pll_400mhz
    SOURCES 03_clocks_pll_400mhz/main.c
    LIBS    stm32h7_board stm32h7_time
)

stm32h7_add_executable(lesson_04_uart_printf
    SOURCES 04_uart_printf/main.c
    LIBS    stm32h7_board stm32h7_time
)

stm32h7_add_executable(lesson_05_pwm_timer
    SOURCES 05_pwm_timer/main.c
    LIBS    stm32h7_board stm32h7_time
)

# Lesson 06: same task written three ways so you can compare code & binary size
stm32h7_add_executable(lesson_06_reg
    SOURCES 06_reg_vs_ll_vs_hal/main_reg.c
)

stm32h7_add_executable(lesson_06_ll
    SOURCES 06_reg_vs_ll_vs_hal/main_ll.c
    LIBS    stm32h7_ll
)

stm32h7_add_executable(lesson_06_hal
    SOURCES 06_reg_vs_ll_vs_hal/main_hal.c
    LIBS    stm32h7_hal
)

# FreeRTOS lessons (do NOT link stm32h7_time - FreeRTOS owns SysTick_Handler)
stm32h7_add_executable(lesson_07_freertos_blinky
    SOURCES 07_freertos_blinky/main.c
    LIBS    stm32h7_board freertos_kernel
)

stm32h7_add_executable(lesson_08_freertos_queues_sync
    SOURCES 08_freertos_queues_sync/main.c
    LIBS    stm32h7_board freertos_kernel
)
