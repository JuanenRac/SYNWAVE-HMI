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
add_executable(test_freshness test_freshness.cpp)
target_include_directories(test_freshness PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_freshness COMMAND test_freshness)

add_executable(test_led test_led.cpp)
target_include_directories(test_led PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
add_test(NAME test_led COMMAND test_led)
