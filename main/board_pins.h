// =============================================================================
// SYNWAVE - main/board_pins.h
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Pins of the Guition JC1060P470C (ESP32-P4 with ESP32-C6, 7-inch 1024 x 600): taken from the maker's documents
// and used before on the same display. The pins of the native USB port (24 and 25) are never used here.
#pragma once

// I2C: the touch controller
#define BOARD_PIN_I2C_SDA 7
#define BOARD_PIN_I2C_SCL 8

// The codec ES8311 of the loudspeaker (its control is on the I2C above) and the switch of the amplifier.
#define BOARD_PIN_I2S_MCLK 13
#define BOARD_PIN_I2S_SCLK 12
#define BOARD_PIN_I2S_LRCK 10
#define BOARD_PIN_I2S_DOUT 9
#define BOARD_PIN_AMPLIFIER 11

// Ethernet: IP101 on RMII; the data pins are the default ones of the chip
#define BOARD_PIN_ETH_MDC 31
#define BOARD_PIN_ETH_MDIO 52
#define BOARD_PIN_ETH_PHY_RST 51
#define BOARD_PIN_ETH_REF_CLK 50
#define BOARD_ETH_PHY_ADDR 1
#define BOARD_PIN_ETH_TXD0 34
#define BOARD_PIN_ETH_TXD1 35
#define BOARD_PIN_ETH_TX_EN 49
#define BOARD_PIN_ETH_RXD0 29
#define BOARD_PIN_ETH_RXD1 30
#define BOARD_PIN_ETH_CRS_DV 28

// the power of the MIPI-DSI interface: internal regulator
#define BOARD_DSI_LDO_CHANNEL 3
#define BOARD_DSI_LDO_MV 2500

#define BOARD_SCREEN_WIDTH 1024
#define BOARD_SCREEN_HEIGHT 600
