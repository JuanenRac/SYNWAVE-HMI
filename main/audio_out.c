/* =============================================================================
 * SYNWAVE - main/audio_out.c
 * Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
 * GPL-3.0-or-later - see LICENSE
 * ===========================================================================*/
#include "audio_out.h"

#include <stdbool.h>

#include "board_pins.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"

#define AUDIO_RATE 16000
/* of 100: the codec and the amplifier give more than the loudspeaker of 3 W should be asked for */
#define AUDIO_VOLUME_MOST 70

static const char* TAG = "audio";
static esp_codec_dev_handle_t s_codec = NULL;
static bool s_open = false;
static int s_volume = -1;

esp_err_t audio_out_start(i2c_master_bus_handle_t bus) {
  if (s_codec != NULL) return ESP_OK;
  if (bus == NULL) return ESP_ERR_INVALID_STATE;
  i2s_chan_handle_t tx = NULL;
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.auto_clear = true;
  ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &tx, NULL), TAG, "the I2S channel");
  const i2s_std_config_t standard = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_RATE),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
      .gpio_cfg = {.mclk = BOARD_PIN_I2S_MCLK, .bclk = BOARD_PIN_I2S_SCLK, .ws = BOARD_PIN_I2S_LRCK, .dout = BOARD_PIN_I2S_DOUT, .din = I2S_GPIO_UNUSED},
  };
  ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(tx, &standard), TAG, "the I2S format");
  ESP_RETURN_ON_ERROR(i2s_channel_enable(tx), TAG, "the I2S channel on");

  audio_codec_i2s_cfg_t i2s = {.port = I2S_NUM_0, .rx_handle = NULL, .tx_handle = tx};
  audio_codec_i2c_cfg_t i2c = {.port = I2C_NUM_0, .addr = ES8311_CODEC_DEFAULT_ADDR, .bus_handle = bus};
  es8311_codec_cfg_t es8311 = {0};
  es8311.ctrl_if = audio_codec_new_i2c_ctrl(&i2c);
  es8311.gpio_if = audio_codec_new_gpio();
  es8311.codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC;
  es8311.pa_pin = BOARD_PIN_AMPLIFIER;
  es8311.use_mclk = true;
  es8311.hw_gain.pa_voltage = 5.0;
  es8311.hw_gain.codec_dac_voltage = 3.3;
  esp_codec_dev_cfg_t device = {.dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = es8311_codec_new(&es8311), .data_if = audio_codec_new_i2s_data(&i2s)};
  if (device.codec_if == NULL || device.data_if == NULL) return ESP_FAIL;
  s_codec = esp_codec_dev_new(&device);
  return s_codec != NULL ? ESP_OK : ESP_FAIL;
}

esp_err_t audio_out_write(const void* sound, size_t bytes, int volume) {
  if (s_codec == NULL) return ESP_ERR_INVALID_STATE;
  if (!s_open) {
    esp_codec_dev_sample_info_t format = {.bits_per_sample = 16, .channel = 1, .channel_mask = 0, .sample_rate = AUDIO_RATE};
    if (esp_codec_dev_open(s_codec, &format) != ESP_CODEC_DEV_OK) return ESP_FAIL;
    s_open = true;
    s_volume = -1;
  }
  const int wanted = volume < 0 ? 0 : (volume > 100 ? 100 : volume);
  if (wanted != s_volume) {
    esp_codec_dev_set_out_vol(s_codec, wanted * AUDIO_VOLUME_MOST / 100);
    s_volume = wanted;
  }
  return esp_codec_dev_write(s_codec, (void*)sound, (int)bytes) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL;
}

void audio_out_close(void) {
  if (s_codec != NULL && s_open) {
    esp_codec_dev_close(s_codec);
    s_open = false;
  }
}
