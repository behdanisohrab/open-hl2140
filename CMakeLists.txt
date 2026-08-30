cmake_minimum_required(VERSION 3.10)
project(hl2140-driver C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include(FindPkgConfig)
pkg_check_modules(LIBUSB REQUIRED libusb-1.0)
pkg_check_modules(CUPS REQUIRED cups)

include_directories(
    include
    ${LIBUSB_INCLUDE_DIRS}
    ${CUPS_INCLUDE_DIRS}
)

# Core Library
add_library(hl2140 STATIC
    src/hl2140_protocol.c
    src/hl2140_encoder.c
    src/hl2140_status.c
    src/hl2140_usb.c
)
target_link_libraries(hl2140 ${LIBUSB_LIBRARIES})

# Diagnostic CLI Tool
add_executable(hl2140-tool src/main_tool.c)
target_link_libraries(hl2140-tool hl2140 ${LIBUSB_LIBRARIES} m)

# Modern CUPS Filter (PWG Raster -> HL-2140 HBP Stream)
add_executable(rastertohl2140 src/rastertohl2140.c)
target_link_libraries(rastertohl2140 hl2140 ${CUPS_LIBRARIES} m)

# Enable Testing
enable_testing()

add_executable(test_protocol tests/test_protocol.c)
target_link_libraries(test_protocol hl2140)
add_test(NAME test_protocol COMMAND test_protocol)

add_executable(test_encoder tests/test_encoder.c)
target_link_libraries(test_encoder hl2140)
add_test(NAME test_encoder COMMAND test_encoder)

add_executable(test_status tests/test_status.c)
target_link_libraries(test_status hl2140)
add_test(NAME test_status COMMAND test_status)

# Install Rules
install(TARGETS rastertohl2140 DESTINATION /usr/lib/cups/filter)
install(TARGETS hl2140-tool DESTINATION /usr/local/bin)
