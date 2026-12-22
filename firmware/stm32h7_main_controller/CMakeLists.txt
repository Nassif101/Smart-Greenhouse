# Smart Greenhouse Main Controller Firmware (STM32H743ZIT6)

option(LINK_ON_USB "JSON lines on the USB console instead of the ESP32 pins" OFF)

stm32h7_add_executable(greenhouse_main_controller
    SOURCES
        Core/main.c
        App/control.c
        App/cooling.c
        App/lighting.c
        App/messages.c
        App/settings.c
        App/watering.c
        Drivers/analog.c
        Drivers/i2c_sensors.c
        Drivers/outputs.c
        Drivers/serial.c
        Drivers/storage.c
        Drivers/watchdog.c
    INCLUDES
        "${CMAKE_CURRENT_SOURCE_DIR}/App"
        "${CMAKE_CURRENT_SOURCE_DIR}/Drivers"
        "${CMAKE_CURRENT_SOURCE_DIR}/../common"
        "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/jsmn"
    DEFINES
        $<$<BOOL:${LINK_ON_USB}>:LINK_ON_USB=1>
    LIBS
        stm32h7_board
        stm32h7_hal
        freertos_kernel
        m
)
