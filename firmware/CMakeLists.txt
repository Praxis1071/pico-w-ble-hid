cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(pico_w_ble_hid C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(pico_w_ble_hid
    main.c
)

target_include_directories(pico_w_ble_hid PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

# Keep CYW43 Bluetooth transport, but compile out Wi-Fi/TCP-IP networking.
target_link_libraries(pico_w_ble_hid PRIVATE
    pico_stdlib
    pico_cyw43_arch_none
    pico_btstack_cyw43
    pico_btstack_ble
)

pico_btstack_make_gatt_header(pico_w_ble_hid PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/pico_w_ble_hid.gatt
)

pico_enable_stdio_usb(pico_w_ble_hid 1)
pico_enable_stdio_uart(pico_w_ble_hid 0)

pico_add_extra_outputs(pico_w_ble_hid)
