# =============================================================================
# SYNWAVE - tests/screens/CMakeLists.txt
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
# The screen simulator: main/ui.cpp (the real screens, LVGL 9) built for a computer, one picture per language, theme
# and page. Built by the workflow hmi-screens.yml; neither the tests nor the firmware know this folder.
cmake_minimum_required(VERSION 3.22)
project(synwave_hmi_screens C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(LV_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE STRING "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
# the version main/idf_component.yml asks for (v9.3.0)
FetchContent_Declare(lvgl GIT_REPOSITORY https://github.com/lvgl/lvgl.git GIT_TAG c033a98afddd65aaafeebea625382a94020fe4a7)
FetchContent_MakeAvailable(lvgl)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
file(GLOB FONTS "${ROOT}/main/fonts/*.c")
add_executable(synwave_screens main.cpp "${ROOT}/main/ui.cpp" "${ROOT}/main/ui_data.cpp" "${ROOT}/main/ui_home.cpp" "${ROOT}/main/splash.cpp" "${ROOT}/main/ui_lists.cpp" "${ROOT}/main/ui_streams.cpp" "${ROOT}/main/ui_dab_network.cpp" "${ROOT}/main/ui_edit.cpp" "${ROOT}/main/ui_rf.cpp" "${ROOT}/main/ui_phone.cpp" "${ROOT}/main/ui_clock.cpp" "${ROOT}/main/ui_processor.cpp" "${ROOT}/main/ui_audio.cpp" "${ROOT}/main/ui_card.cpp" "${ROOT}/main/meter_widget.cpp" "${ROOT}/main/logo/logo_images.cpp" "${ROOT}/main/logo/logo_data.S" "${ROOT}/main/logo/rds_logo.cpp" ${FONTS})
target_include_directories(synwave_screens PRIVATE "${ROOT}/main" "${ROOT}/core" "${ROOT}/tests")
target_compile_options(synwave_screens PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Werror>)
target_compile_definitions(synwave_screens PRIVATE LV_CONF_PATH="${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h")
# the firmware unpacks the logos with the inflate of the chip; here zlib does it
target_link_libraries(synwave_screens PRIVATE lvgl z m)
