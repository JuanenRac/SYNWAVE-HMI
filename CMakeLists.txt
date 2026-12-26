# =============================================================================
# SYNWAVE - CMakeLists.txt
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "0.1.0")
# FatFs with exFAT, in place of the one of ESP-IDF (main/fatfs/SYNWAVE_CHANGES.txt)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/main/fatfs")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(synwave_hmi)
