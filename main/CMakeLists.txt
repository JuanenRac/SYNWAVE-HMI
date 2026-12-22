# =============================================================================
# SYNWAVE - main/CMakeLists.txt
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
idf_component_register(SRCS "app_main.cpp" INCLUDE_DIRS "../core" PRIV_REQUIRES esp_app_format esp_driver_usb_serial_jtag esp_timer log)
