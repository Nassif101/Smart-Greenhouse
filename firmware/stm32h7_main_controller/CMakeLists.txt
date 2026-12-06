# Smart Greenhouse Main Controller Firmware (STM32H743ZIT6)

stm32h7_add_executable(greenhouse_main_controller
    SOURCES
        Core/main.c
        App/greenhouse_controller.c
        App/safety_manager.c
        App/watering_manager.c
        App/lighting_manager.c
        App/cooling_manager.c
        Services/logger.c
        Services/command_parser.c
    INCLUDES
        "${CMAKE_CURRENT_SOURCE_DIR}/Core"
        "${CMAKE_CURRENT_SOURCE_DIR}/App"
        "${CMAKE_CURRENT_SOURCE_DIR}/Services"
        "${CMAKE_CURRENT_SOURCE_DIR}/Drivers"
    LIBS
        stm32h7_board
        stm32h7_ll
        freertos_kernel
)
