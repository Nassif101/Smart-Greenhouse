cmake_minimum_required(VERSION 3.21)

project(smart_greenhouse_firmware C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(cmake/stm32h7_helpers.cmake)

add_subdirectory(platform)
add_subdirectory(lessons)
add_subdirectory(stm32h7_main_controller)
