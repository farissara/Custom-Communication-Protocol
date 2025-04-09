cmake_minimum_required(VERSION 3.13)

include(/home/farissara/pico/pico-sdk/external/pico_sdk_import.cmake)

project(communicationn C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(communicationn
  protocol.c
)

pico_enable_stdio_usb(communicationn 1)
pico_enable_stdio_uart(communicationn 0)

pico_add_extra_outputs(communicationn)

target_link_libraries(communicationn pico_stdlib)
