cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD waveshare_rp2040_zero CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(rp2040_funprog C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(rp2040_funprog
    src/main.c
    src/usb_descriptors.c
)

target_include_directories(rp2040_funprog PRIVATE
    src
    ch32fun/minichlink/funprog
)

target_compile_options(rp2040_funprog PRIVATE -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-label)

target_link_libraries(rp2040_funprog PRIVATE pico_stdlib tinyusb_device pico_status_led)

# Run everything from RAM, so bit-bang timing does not depend on XIP cache misses.
pico_set_binary_type(rp2040_funprog copy_to_ram)

pico_enable_stdio_usb(rp2040_funprog 0)
pico_enable_stdio_uart(rp2040_funprog 0)

pico_add_extra_outputs(rp2040_funprog)
