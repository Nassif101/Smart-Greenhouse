# Tests that run on the Mac, without any hardware:
#   cmake -S firmware/tests -B firmware/build/tests
#   cmake --build firmware/build/tests
#   ctest --test-dir firmware/build/tests --output-on-failure
cmake_minimum_required(VERSION 3.21)
project(greenhouse_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CONTROLLER "${CMAKE_CURRENT_SOURCE_DIR}/../stm32h7_main_controller")
set(BRIDGE "${CMAKE_CURRENT_SOURCE_DIR}/../esp32_ethernet_comm_board/main")

enable_testing()

# -fno-sanitize-recover makes undefined behaviour fail the test, not just print.
function(greenhouse_test NAME)
    add_executable(${NAME} ${NAME}.c ${ARGN})
    target_include_directories(${NAME} PRIVATE "${CONTROLLER}/App" "${CONTROLLER}/Drivers"
        "${CMAKE_CURRENT_SOURCE_DIR}/../common" "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/jsmn")
    target_compile_options(${NAME} PRIVATE -Wall -Wextra -g
        -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(${NAME} PRIVATE -fsanitize=address,undefined)
    add_test(NAME ${NAME} COMMAND ${NAME})
endfunction()

greenhouse_test(test_outputs)
greenhouse_test(test_analog)
greenhouse_test(test_i2c_sensors)
greenhouse_test(test_settings "${CONTROLLER}/App/settings.c")
greenhouse_test(test_rules "${CONTROLLER}/App/watering.c" "${CONTROLLER}/App/lighting.c"
                           "${CONTROLLER}/App/cooling.c" "${CONTROLLER}/App/settings.c")
greenhouse_test(test_control "${CONTROLLER}/App/control.c" "${CONTROLLER}/App/watering.c"
                             "${CONTROLLER}/App/lighting.c" "${CONTROLLER}/App/cooling.c"
                             "${CONTROLLER}/App/settings.c")
greenhouse_test(test_messages "${CONTROLLER}/App/messages.c" "${CONTROLLER}/App/control.c"
                              "${CONTROLLER}/App/watering.c" "${CONTROLLER}/App/lighting.c"
                              "${CONTROLLER}/App/cooling.c" "${CONTROLLER}/App/settings.c")
greenhouse_test(test_storage)
greenhouse_test(test_bridge "${BRIDGE}/bridge.c"
                            "${CONTROLLER}/App/messages.c" "${CONTROLLER}/App/control.c"
                            "${CONTROLLER}/App/watering.c" "${CONTROLLER}/App/lighting.c"
                            "${CONTROLLER}/App/cooling.c" "${CONTROLLER}/App/settings.c")
target_include_directories(test_bridge PRIVATE "${BRIDGE}")
