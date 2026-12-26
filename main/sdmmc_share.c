// =============================================================================
// SYNWAVE - main/sdmmc_share.c
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See sdmmc_share.h. esp_hosted keeps its own lock to itself, so the linker sends its transfers through here
// (main/CMakeLists.txt: --wrap), and the sectors of the card as well. The lock is taken inside the one of esp_hosted and
// never the other way round. NOT VERIFIED ON A BOARD.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdmmc_cmd.h"
#include "sdmmc_share.h"

static StaticSemaphore_t s_bus_memory;
static SemaphoreHandle_t s_bus;

// Constructors run before the scheduler and before the task esp_hosted starts from its own constructor: the lock exists before any transfer.
__attribute__((constructor)) static void bus_lock_make(void) { s_bus = xSemaphoreCreateRecursiveMutexStatic(&s_bus_memory); }

void synwave_sdmmc_lock(void) {
  if (s_bus != NULL) xSemaphoreTakeRecursive(s_bus, portMAX_DELAY);
}

void synwave_sdmmc_unlock(void) {
  if (s_bus != NULL) xSemaphoreGiveRecursive(s_bus);
}

// ---- the link: esp_hosted 3.1.0, port/os/include/eh_host_port_sdio.h ----
int __real_eh_host_port_sdio_card_init(void* ctx, bool show_config);
int __real_eh_host_port_sdio_read_reg(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __real_eh_host_port_sdio_write_reg(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __real_eh_host_port_sdio_read_block(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __real_eh_host_port_sdio_write_block(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __wrap_eh_host_port_sdio_card_init(void* ctx, bool show_config);
int __wrap_eh_host_port_sdio_read_reg(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __wrap_eh_host_port_sdio_write_reg(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __wrap_eh_host_port_sdio_read_block(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);
int __wrap_eh_host_port_sdio_write_block(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required);

int __wrap_eh_host_port_sdio_card_init(void* ctx, bool show_config) {
  synwave_sdmmc_lock();
  const int result = __real_eh_host_port_sdio_card_init(ctx, show_config);
  synwave_sdmmc_unlock();
  return result;
}

int __wrap_eh_host_port_sdio_read_reg(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required) {
  synwave_sdmmc_lock();
  const int result = __real_eh_host_port_sdio_read_reg(ctx, reg, data, size, lock_required);
  synwave_sdmmc_unlock();
  return result;
}

int __wrap_eh_host_port_sdio_write_reg(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required) {
  synwave_sdmmc_lock();
  const int result = __real_eh_host_port_sdio_write_reg(ctx, reg, data, size, lock_required);
  synwave_sdmmc_unlock();
  return result;
}

int __wrap_eh_host_port_sdio_read_block(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required) {
  synwave_sdmmc_lock();
  const int result = __real_eh_host_port_sdio_read_block(ctx, reg, data, size, lock_required);
  synwave_sdmmc_unlock();
  return result;
}

int __wrap_eh_host_port_sdio_write_block(void* ctx, uint32_t reg, uint8_t* data, uint16_t size, bool lock_required) {
  synwave_sdmmc_lock();
  const int result = __real_eh_host_port_sdio_write_block(ctx, reg, data, size, lock_required);
  synwave_sdmmc_unlock();
  return result;
}

// ---- the card: the sectors FAT reads and writes ----
esp_err_t __real_sdmmc_read_sectors(sdmmc_card_t* card, void* dst, size_t start_sector, size_t sector_count);
esp_err_t __real_sdmmc_write_sectors(sdmmc_card_t* card, const void* src, size_t start_sector, size_t sector_count);
esp_err_t __wrap_sdmmc_read_sectors(sdmmc_card_t* card, void* dst, size_t start_sector, size_t sector_count);
esp_err_t __wrap_sdmmc_write_sectors(sdmmc_card_t* card, const void* src, size_t start_sector, size_t sector_count);

esp_err_t __wrap_sdmmc_read_sectors(sdmmc_card_t* card, void* dst, size_t start_sector, size_t sector_count) {
  synwave_sdmmc_lock();
  const esp_err_t result = __real_sdmmc_read_sectors(card, dst, start_sector, sector_count);
  synwave_sdmmc_unlock();
  return result;
}

esp_err_t __wrap_sdmmc_write_sectors(sdmmc_card_t* card, const void* src, size_t start_sector, size_t sector_count) {
  synwave_sdmmc_lock();
  const esp_err_t result = __real_sdmmc_write_sectors(card, src, start_sector, sector_count);
  synwave_sdmmc_unlock();
  return result;
}
