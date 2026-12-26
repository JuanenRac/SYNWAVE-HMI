# =============================================================================
# SYNWAVE - tests/CMakeLists.txt
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
cmake_minimum_required(VERSION 3.22)
project(synwave_hmi_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/W4 /WX)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()

# The tool that ties the udev rule of the display to its USB port.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME test_udev_rule COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_udev_rule.py")
endif()
add_executable(test_freshness test_freshness.cpp)
target_include_directories(test_freshness PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_freshness COMMAND test_freshness)

add_executable(test_led test_led.cpp)
target_include_directories(test_led PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_led COMMAND test_led)

add_executable(test_menu test_menu.cpp)
target_include_directories(test_menu PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_menu COMMAND test_menu)

add_executable(test_clock test_clock.cpp)
target_include_directories(test_clock PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_clock COMMAND test_clock)

add_executable(test_processor test_processor.cpp)
target_include_directories(test_processor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_processor COMMAND test_processor)

add_executable(test_audio test_audio.cpp)
target_include_directories(test_audio PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_audio COMMAND test_audio)

add_executable(test_build_settings test_build_settings.cpp)
target_compile_definitions(test_build_settings PRIVATE "SYNWAVE_REPO_ROOT=\"${CMAKE_CURRENT_SOURCE_DIR}/..\"")
add_test(NAME test_build_settings COMMAND test_build_settings)

# Coverage-gap cases of test_led, each registered on its own so that the CI log lists them by name.
foreach(gap_case IN ITEMS
    gap_tiny_strips
    config_rejects_zero_current
    config_rejects_usb_pins
    gap_zero_current_limit
    gap_disabled_over_budget
    gap_last_limited_after_unchanged
    gap_time_near_wrap
    clock_wrap_keeps_phase
    gap_config_keys)
  add_test(NAME test_led_${gap_case} COMMAND test_led ${gap_case})
endforeach()

# The USB link: both ends on a simulated port, one test for each case.
add_executable(test_link test_link.cpp)
target_include_directories(test_link PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core" "${CMAKE_CURRENT_SOURCE_DIR}/../core/link")
foreach(link_case IN ITEMS
    frame_format
    noise_and_cuts
    json_reader
    view_of_each_state
    data_older_than_3_s
    session_on_a_simulated_port
    mute_orders
    commands_on_the_service
    state_from_the_server
    configuration
    firmware_loop_follows_the_server
    supervisor_interface
    lists_over_usb
    settings_and_led_state
    settings_that_are_refused)
  add_test(NAME test_link_${link_case} COMMAND test_link ${link_case})
endforeach()

# The service itself needs Linux (serial port and sockets); it is compiled here so that CI checks it.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(Threads REQUIRED)
  add_executable(synwave-hmi-link ../core/link/main_linux.cpp)
  target_include_directories(synwave-hmi-link PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core" "${CMAKE_CURRENT_SOURCE_DIR}/../core/link")
  target_link_libraries(synwave-hmi-link PRIVATE Threads::Threads)
  add_test(NAME synwave_hmi_link_needs_a_configuration COMMAND synwave-hmi-link)
  set_tests_properties(synwave_hmi_link_needs_a_configuration PROPERTIES WILL_FAIL TRUE)

  # The supervisor channel on a real local socket, against the simulated supervisor.
  add_executable(test_supervisor_socket test_supervisor_socket.cpp)
  target_include_directories(test_supervisor_socket PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core" "${CMAKE_CURRENT_SOURCE_DIR}/../core/link")
  target_link_libraries(test_supervisor_socket PRIVATE Threads::Threads)
  add_test(NAME test_supervisor_socket COMMAND test_supervisor_socket)
endif()

# The pages over the USB link: requests, answers in parts, live data and what happens when the link goes.
add_executable(test_usb_api test_usb_api.cpp)
target_include_directories(test_usb_api PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_usb_api COMMAND test_usb_api)

# The technician code that authorises an update from the screen.
add_executable(test_tech_code test_tech_code.cpp)
target_include_directories(test_tech_code PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_tech_code COMMAND test_tech_code)

# What the pages read from the server.
add_executable(test_detail test_detail.cpp)
target_include_directories(test_detail PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_detail COMMAND test_detail)

# The screen without hardware: settings, themes, texts, server answers and what an update must pass.
add_executable(test_panel_core test_panel_core.cpp)
target_include_directories(test_panel_core PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_panel_core COMMAND test_panel_core)

# The settings on the microSD card: the file, its cryptography and how it is written.
add_executable(test_settings_file test_settings_file.cpp)
target_include_directories(test_settings_file PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_settings_file COMMAND test_settings_file)

# The network settings of a DAB multiplex and the external encoder of a station.
add_executable(test_dab_network test_dab_network.cpp)
target_include_directories(test_dab_network PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_dab_network COMMAND test_dab_network)

# What the screen changes of RDS and of the output level.
add_executable(test_editing test_editing.cpp)
target_include_directories(test_editing PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_editing COMMAND test_editing)

# The RF analyzer screens: what they read and what they send.
add_executable(test_rf_view test_rf_view.cpp)
target_include_directories(test_rf_view PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_rf_view COMMAND test_rf_view)

# Why the screen has no data from the server.
add_executable(test_link_reason test_link_reason.cpp)
target_include_directories(test_link_reason PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_link_reason COMMAND test_link_reason)

# The movement of the level meters.
add_executable(test_meter test_meter.cpp)
target_include_directories(test_meter PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_meter COMMAND test_meter)

# The level stream of the server.
add_executable(test_live_levels test_live_levels.cpp)
target_include_directories(test_live_levels PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_live_levels COMMAND test_live_levels)

# EDI reception, level calibration and the programs of the server.
add_executable(test_extras test_extras.cpp)
target_include_directories(test_extras PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_extras COMMAND test_extras)

# The paired phones seen from the screen: the frames of the cable and the bytes of a phone.
add_executable(test_phone test_phone.cpp)
target_include_directories(test_phone PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_phone COMMAND test_phone)
