# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(SpeccyTester C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1
add_executable(SpeccyTester
    SpeccyTester.cpp
    capture.cpp
)

# Generate PIO header for WS2812
pico_generate_pio_header(SpeccyTester ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

# Generate PIO header for capture8
pico_generate_pio_header(SpeccyTester ${CMAKE_CURRENT_LIST_DIR}/capture8.pio)


pico_set_program_name(SpeccyTester "SpeccyTester")
pico_set_program_version(SpeccyTester "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(SpeccyTester 0)
pico_enable_stdio_usb(SpeccyTester 1)

# Enable USB boot for easy firmware updates (no BOOTSEL button needed)
# This allows the device to enter bootloader mode via USB
# pico_set_binary_type(SpeccyTester copy_to_ram)  # Uncomment if needed

# Add the standard library to the build
target_link_libraries(SpeccyTester
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(SpeccyTester PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${PICO_EXTRAS_PATH}/src
)

# Add any user requested libraries
target_link_libraries(SpeccyTester 
        hardware_dma
        hardware_pio
        hardware_clocks
        pico_bootsel_via_double_reset
        )

pico_add_extra_outputs(SpeccyTester)

