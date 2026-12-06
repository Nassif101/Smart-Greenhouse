# Shared STM32H743ZI platform libraries:
#   stm32h7_base     - startup, SystemInit, syscalls, CMSIS headers, linker script, CPU flags
#   stm32h7_board    - bare-metal 400 MHz clock setup + USART3 VCP (printf)
#   stm32h7_time     - bare-metal 1 ms SysTick timebase (do NOT combine with FreeRTOS)
#   stm32h7_ll       - ST Low-Layer (LL) drivers
#   stm32h7_hal      - ST Hardware Abstraction Layer (HAL) drivers
#   freertos_kernel  - FreeRTOS v11 kernel (Cortex-M7 / ARM_CM4F port + heap_4)

set(THIRD_PARTY_DIR "${CMAKE_SOURCE_DIR}/third_party")
set(CMSIS_CORE_INC  "${THIRD_PARTY_DIR}/cmsis_core/Include")
set(CMSIS_DEV_INC   "${THIRD_PARTY_DIR}/cmsis_device_h7/Include")
set(HAL_DIR         "${THIRD_PARTY_DIR}/stm32h7xx_hal_driver")
set(FREERTOS_DIR    "${THIRD_PARTY_DIR}/freertos_kernel")

set(MCU_FLAGS
    -mcpu=cortex-m7
    -mthumb
    -mfpu=fpv5-d16
    -mfloat-abi=hard
)

set(LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker/stm32h743zi_flash.ld")

# ---- 1. Base target (OBJECT library so vector table is always linked) ----
add_library(stm32h7_base OBJECT
    startup/startup_stm32h7.c
    system/system_stm32h7.c
    system/syscalls.c
)

target_include_directories(stm32h7_base PUBLIC
    "${CMSIS_CORE_INC}"
    "${CMSIS_DEV_INC}"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/board"
)

target_compile_definitions(stm32h7_base PUBLIC
    STM32H743xx
    HSE_VALUE=8000000UL
)

target_compile_options(stm32h7_base PUBLIC
    ${MCU_FLAGS}
    -Wall
    -Wextra
    -Wno-unused-parameter
    -ffunction-sections
    -fdata-sections
    -fno-common
    $<$<CONFIG:Debug>:-Og -g3>
    $<$<CONFIG:Release>:-O2 -g>
)

target_link_options(stm32h7_base PUBLIC
    ${MCU_FLAGS}
    --specs=nano.specs
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    -T "${LINKER_SCRIPT}"
)

# ---- 2. Board helpers (clock + USART3 VCP printf) ----
add_library(stm32h7_board STATIC
    board/board_clock.c
    board/board_uart.c
)
target_link_libraries(stm32h7_board PUBLIC stm32h7_base)

# ---- 3. Bare-metal SysTick timebase ----
add_library(stm32h7_time STATIC
    board/board_time.c
)
target_link_libraries(stm32h7_time PUBLIC stm32h7_base)

# ---- 4. ST Low-Layer (LL) drivers ----
add_library(stm32h7_ll STATIC
    "${HAL_DIR}/Src/stm32h7xx_ll_utils.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_rcc.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_gpio.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_usart.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_tim.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_adc.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_i2c.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_spi.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_exti.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_dma.c"
    "${HAL_DIR}/Src/stm32h7xx_ll_pwr.c"
)
target_compile_definitions(stm32h7_ll PUBLIC USE_FULL_LL_DRIVER)
target_include_directories(stm32h7_ll PUBLIC "${HAL_DIR}/Inc")
target_compile_options(stm32h7_ll PRIVATE -Wno-unused-parameter -Wno-sign-compare)
target_link_libraries(stm32h7_ll PUBLIC stm32h7_base)

# ---- 5. ST HAL drivers ----
add_library(stm32h7_hal STATIC
    "${HAL_DIR}/Src/stm32h7xx_hal.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_cortex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_rcc.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_rcc_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_pwr.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_pwr_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_flash.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_flash_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_gpio.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_dma.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_dma_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_uart.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_uart_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_tim.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_tim_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_adc.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_adc_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_i2c.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_i2c_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_spi.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_spi_ex.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_exti.c"
    "${HAL_DIR}/Src/stm32h7xx_hal_iwdg.c"
)
target_compile_definitions(stm32h7_hal PUBLIC USE_HAL_DRIVER)
target_include_directories(stm32h7_hal PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/hal_conf"
    "${HAL_DIR}/Inc"
)
target_compile_options(stm32h7_hal PRIVATE -Wno-unused-parameter -Wno-sign-compare)
target_link_libraries(stm32h7_hal PUBLIC stm32h7_base)

# ---- 6. FreeRTOS Kernel (Cortex-M7 r1p1 uses GCC/ARM_CM4F port) ----
add_library(freertos_kernel STATIC
    "${FREERTOS_DIR}/tasks.c"
    "${FREERTOS_DIR}/queue.c"
    "${FREERTOS_DIR}/list.c"
    "${FREERTOS_DIR}/timers.c"
    "${FREERTOS_DIR}/event_groups.c"
    "${FREERTOS_DIR}/stream_buffer.c"
    "${FREERTOS_DIR}/portable/GCC/ARM_CM4F/port.c"
    "${FREERTOS_DIR}/portable/MemMang/heap_4.c"
    freertos/freertos_hooks.c
)
target_include_directories(freertos_kernel PUBLIC
    "${FREERTOS_DIR}/include"
    "${FREERTOS_DIR}/portable/GCC/ARM_CM4F"
    "${CMAKE_CURRENT_SOURCE_DIR}/freertos"
)
target_compile_options(freertos_kernel PRIVATE -Wno-unused-parameter)
target_link_libraries(freertos_kernel PUBLIC stm32h7_base)
