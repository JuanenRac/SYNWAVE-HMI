# =============================================================================
# SYNWAVE - main/CMakeLists.txt
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
# It names no requirement, so that it sees every component and the managed ones.
file(GLOB SYNWAVE_FONTS "${CMAKE_CURRENT_LIST_DIR}/fonts/*.c")
idf_component_register(SRCS "app_main.cpp" "board.c" "audio_out.c" "ui_audio.cpp" "net.cpp" "store.cpp" "ui.cpp" "ui_data.cpp" "ui_home.cpp" "splash.cpp" "ui_lists.cpp" "ui_streams.cpp" "ui_dab_network.cpp" "ui_edit.cpp" "ui_rf.cpp" "ui_phone.cpp" "phone.cpp" "ui_processor.cpp" "meter_widget.cpp" "update.cpp" "wifi.c" "logo/logo_images.cpp" "logo/logo_data.S" ${SYNWAVE_FONTS}
                       INCLUDE_DIRS "." "../core")
# LVGL calls the allocator of board.c (CONFIG_LV_USE_CUSTOM_MALLOC): the linker has to take it before it looks for it
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u lv_mem_init")
