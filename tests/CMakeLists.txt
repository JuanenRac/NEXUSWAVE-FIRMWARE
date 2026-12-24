# NEXUSWAVE-FIRMWARE host tests: the hardware-independent core, built with any C++17 compiler.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
cmake_minimum_required(VERSION 3.16)
project(nexuswave_firmware_host_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

add_executable(test_core test_core.cpp)
add_executable(test_limits test_limits.cpp)

add_executable(test_boot_sequence test_boot_sequence.cpp)

add_executable(test_basics test_basics.cpp)
target_include_directories(test_basics PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../firmware_base/core")

add_executable(test_update_failures test_update_failures.cpp)
target_include_directories(test_update_failures PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../firmware_base/core")

enable_testing()
add_test(NAME core COMMAND test_core)
add_test(NAME limits COMMAND test_limits)
add_test(NAME boot_sequence COMMAND test_boot_sequence)
add_test(NAME basics COMMAND test_basics)
add_test(NAME update_failures COMMAND test_update_failures)

# The MQTT link of a node, on a simulated client. The same link against a real broker: test_node_link_broker.py.
add_executable(test_node_link test_node_link.cpp)
target_include_directories(test_node_link PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../firmware_base/core")
add_test(NAME node_link COMMAND test_node_link)

# The web panel on a simulated node: nothing is shown or changed without a password and a session.
add_executable(test_web_panel test_web_panel.cpp)
target_include_directories(test_web_panel PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../firmware_base/core")
add_test(NAME web_panel COMMAND test_web_panel)
