# Helper function to create an STM32H743ZI firmware executable (.elf + .bin + .hex + .map)
# and print flash/RAM usage after every build.

function(stm32h7_add_executable TARGET_NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDES;LIBS;DEFINES" ${ARGN})

    add_executable(${TARGET_NAME} ${ARG_SOURCES})
    set_target_properties(${TARGET_NAME} PROPERTIES SUFFIX ".elf")

    if(ARG_INCLUDES)
        target_include_directories(${TARGET_NAME} PRIVATE ${ARG_INCLUDES})
    endif()

    if(ARG_DEFINES)
        target_compile_definitions(${TARGET_NAME} PRIVATE ${ARG_DEFINES})
    endif()

    # Every executable gets the shared startup, system, syscalls, linker script,
    # and Cortex-M7 compiler/linker flags via stm32h7_base.
    target_link_libraries(${TARGET_NAME} PRIVATE stm32h7_base ${ARG_LIBS})

    # Generate a linker map file so you can inspect symbol/section sizes.
    target_link_options(${TARGET_NAME} PRIVATE
        "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.map"
    )

    # Produce .bin and .hex files and display size summary after linking.
    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${TARGET_NAME}> ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.bin
        COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${TARGET_NAME}> ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.hex
        COMMAND ${CMAKE_SIZE} --format=berkeley $<TARGET_FILE:${TARGET_NAME}>
        COMMENT "Generating ${TARGET_NAME}.bin/.hex and reporting size"
    )

    # Convenience flash target: `cmake --build build --target flash_<name>`
    find_program(OPENOCD_EXECUTABLE openocd)
    if(OPENOCD_EXECUTABLE)
        add_custom_target(flash_${TARGET_NAME}
            DEPENDS ${TARGET_NAME}
            COMMAND ${OPENOCD_EXECUTABLE}
                -f "${CMAKE_SOURCE_DIR}/tools/openocd_nucleo_h743zi2.cfg"
                -c "program $<TARGET_FILE:${TARGET_NAME}> verify reset exit"
            USES_TERMINAL
            COMMENT "Flashing ${TARGET_NAME}.elf via OpenOCD"
        )
    endif()
endfunction()
