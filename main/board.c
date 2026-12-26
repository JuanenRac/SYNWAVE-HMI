// =============================================================================
// SYNWAVE - main/board.c
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The MIPI-DSI panel JD9165, the backlight, the touch controller GT911 and the IP101 cable network of the display.
#include "board.h"

#include <stdio.h>
#include <string.h>

#include "board_pins.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_lcd_jd9165.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_heap_caps.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if !CONFIG_SYNWAVE_LCD_PANEL_OLD
#include "panel_init_new.h"
#endif

static const char* TAG = "board";

static esp_lcd_panel_handle_t s_panel = NULL;
static esp_lcd_panel_io_handle_t s_panel_io = NULL;
static i2c_master_bus_handle_t s_i2c = NULL;
static volatile bool s_link = false;
static char s_address[20] = "";
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

// ---- backlight ----
void board_backlight(int percent) {
#if CONFIG_SYNWAVE_LCD_BACKLIGHT_GPIO >= 0
  static bool ready = false;
  if (!ready) {
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT, .timer_num = LEDC_TIMER_0, .freq_hz = 20000, .clk_cfg = LEDC_AUTO_CLK};   // 20 kHz like the maker's program: 5 kHz can beat with the picture
    const ledc_channel_config_t channel = {
        .gpio_num = CONFIG_SYNWAVE_LCD_BACKLIGHT_GPIO, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0, .duty = 0, .hpoint = 0};
    if (ledc_timer_config(&timer) != ESP_OK || ledc_channel_config(&channel) != ESP_OK) {
      ESP_LOGE(TAG, "backlight: the PWM on GPIO%d could not be set up", CONFIG_SYNWAVE_LCD_BACKLIGHT_GPIO);
      return;
    }
    ready = true;
  }
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
#if CONFIG_SYNWAVE_LCD_BACKLIGHT_INVERT
  percent = 100 - percent;
#endif
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (1023 * percent) / 100);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
#else
  (void)percent;
#endif
}

// ---- screen ----
esp_err_t board_display_start(void) {
  esp_ldo_channel_handle_t power = NULL;
  const esp_ldo_channel_config_t ldo = {.chan_id = BOARD_DSI_LDO_CHANNEL, .voltage_mv = BOARD_DSI_LDO_MV};
  ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo, &power), TAG, "the regulator of the display interface");

  esp_lcd_dsi_bus_handle_t bus = NULL;
  // The reference clock of the PHY of the bus is named, as the maker's own program for the chip revision 3 does: a bare 0 leaves it to the driver, which chose another one than the maker.
#if CONFIG_ESP32P4_SELECTS_REV_LESS_V3
  const mipi_dsi_phy_clock_source_t phy_clock = MIPI_DSI_PHY_PLLREF_CLK_SRC_DEFAULT_LEGACY;
#else
  const mipi_dsi_phy_clock_source_t phy_clock = MIPI_DSI_PHY_PLLREF_CLK_SRC_DEFAULT;
#endif
  const esp_lcd_dsi_bus_config_t bus_config = {.bus_id = 0, .num_data_lanes = 2, .phy_clk_src = phy_clock, .lane_bit_rate_mbps = CONFIG_SYNWAVE_LCD_LANE_MBPS};
  ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_config, &bus), TAG, "the MIPI-DSI bus");

  const esp_lcd_dbi_io_config_t io_config = {.virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8};
  ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(bus, &io_config, &s_panel_io), TAG, "the command channel of the panel");

  static esp_lcd_dpi_panel_config_t dpi = {
      .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
      .dpi_clock_freq_mhz = CONFIG_SYNWAVE_LCD_DPI_CLOCK_MHZ,
      .virtual_channel = 0,
      .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565,
      .num_fbs = 1,
      .video_timing =
          {
              .h_size = BOARD_SCREEN_WIDTH,
              .v_size = BOARD_SCREEN_HEIGHT,
              .hsync_pulse_width = CONFIG_SYNWAVE_LCD_HSYNC,
              .hsync_back_porch = CONFIG_SYNWAVE_LCD_HBP,
              .hsync_front_porch = CONFIG_SYNWAVE_LCD_HFP,
              .vsync_pulse_width = CONFIG_SYNWAVE_LCD_VSYNC,
              .vsync_back_porch = CONFIG_SYNWAVE_LCD_VBP,
              .vsync_front_porch = CONFIG_SYNWAVE_LCD_VFP,
          },
      .flags.use_dma2d = true,
  };
  static jd9165_vendor_config_t vendor;
#if CONFIG_SYNWAVE_LCD_PANEL_OLD
  vendor.init_cmds = NULL;   // the default table of the component is the one of the old panel
  vendor.init_cmds_size = 0;
#else
  vendor.init_cmds = kNewPanelInit;
  vendor.init_cmds_size = (uint16_t)(sizeof(kNewPanelInit) / sizeof(kNewPanelInit[0]));
#endif
  vendor.mipi_config.dsi_bus = bus;
  vendor.mipi_config.dpi_config = &dpi;
  const esp_lcd_panel_dev_config_t panel_config = {
      .reset_gpio_num = CONFIG_SYNWAVE_LCD_RST_GPIO, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB, .bits_per_pixel = 16, .vendor_config = &vendor};
  ESP_RETURN_ON_ERROR(esp_lcd_new_panel_jd9165(s_panel_io, &panel_config, &s_panel), TAG, "the panel driver");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "the reset of the panel");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "the start of the panel");

  ESP_LOGI(TAG, "panel started: %d x %d, clock %d MHz, lanes %d Mbps, h %d/%d/%d, v %d/%d/%d, reset GPIO%d", BOARD_SCREEN_WIDTH, BOARD_SCREEN_HEIGHT, CONFIG_SYNWAVE_LCD_DPI_CLOCK_MHZ,
           CONFIG_SYNWAVE_LCD_LANE_MBPS, CONFIG_SYNWAVE_LCD_HSYNC, CONFIG_SYNWAVE_LCD_HBP, CONFIG_SYNWAVE_LCD_HFP, CONFIG_SYNWAVE_LCD_VSYNC, CONFIG_SYNWAVE_LCD_VBP, CONFIG_SYNWAVE_LCD_VFP,
           CONFIG_SYNWAVE_LCD_RST_GPIO);
  // A pattern of the interface survives a restart of the chip: a start that does not ask for the bars must still switch them off, or the ones of an earlier start stay on the glass.
  const esp_err_t cleared = esp_lcd_dpi_panel_set_pattern(s_panel, MIPI_DSI_PATTERN_NONE);
  if (cleared != ESP_OK) ESP_LOGW(TAG, "the pattern of the interface could not be cleared: %s", esp_err_to_name(cleared));
#if CONFIG_SYNWAVE_LCD_TEST_BARS_MS > 0
  if (esp_lcd_dpi_panel_set_pattern(s_panel, MIPI_DSI_PATTERN_BAR_VERTICAL) == ESP_OK) {
    board_backlight(80);
    ESP_LOGI(TAG, "colour bars of the interface for %d ms: if the glass stays dark or shows noise here, the panel table or the timing is wrong", CONFIG_SYNWAVE_LCD_TEST_BARS_MS);
    vTaskDelay(pdMS_TO_TICKS(CONFIG_SYNWAVE_LCD_TEST_BARS_MS));
    const esp_err_t off = esp_lcd_dpi_panel_set_pattern(s_panel, MIPI_DSI_PATTERN_NONE);
    if (off != ESP_OK) ESP_LOGW(TAG, "the colour bars could not be switched off: %s", esp_err_to_name(off));
    vTaskDelay(pdMS_TO_TICKS(100));   // the first picture of the screen is drawn only after the interface is back on the frame buffer
  }
#endif
  return ESP_OK;
}

#if CONFIG_LCD_DSI_ISR_CACHE_SAFE
// The panel keeps refreshing while the flash is erased or written (copy of a firmware slot, an update): the DMA that sends the frame from external RAM is started again for
// every frame by an interrupt, and that interrupt was not allowed to run while the flash stops the caches, so the panel ran out of pixels and showed a blue frame
// (CONFIG_LCD_DSI_ISR_CACHE_SAFE, sdkconfig.defaults). With that option the driver takes only callbacks in internal RAM with a context in internal RAM; the one of
// esp_lvgl_port is in flash and is refused (an error in the log at start), so this one, in IRAM, tells LVGL that a piece of the screen was sent. It runs from the
// interrupt of the 2D-DMA, which still waits for the caches, so calling LVGL from it is as before. NOT VERIFIED ON A BOARD.
static DRAM_ATTR lv_display_t* s_flush_display = NULL;

static IRAM_ATTR bool flush_sent(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t* data, void* context) {
  (void)panel;
  (void)data;
  lv_display_t* const* display = (lv_display_t* const*)context;
  if (*display != NULL) lv_display_flush_ready(*display);
  return false;
}
#endif

esp_err_t board_lvgl_start(lv_display_t** display) {
  if (s_panel == NULL) return ESP_ERR_INVALID_STATE;
  lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
  port.task_stack = 16384;
  ESP_RETURN_ON_ERROR(lvgl_port_init(&port), TAG, "the LVGL task");
  const lvgl_port_display_cfg_t config = {
      .io_handle = s_panel_io,
      .panel_handle = s_panel,
      .buffer_size = BOARD_SCREEN_WIDTH * 100,
      .double_buffer = true,
      .hres = BOARD_SCREEN_WIDTH,
      .vres = BOARD_SCREEN_HEIGHT,
      .color_format = LV_COLOR_FORMAT_RGB565,
      .flags = {.buff_spiram = true},
  };
  const lvgl_port_display_dsi_cfg_t dsi = {.flags = {.avoid_tearing = false}};
  *display = lvgl_port_add_disp_dsi(&config, &dsi);
  if (*display == NULL) return ESP_FAIL;
#if CONFIG_LCD_DSI_ISR_CACHE_SAFE
  s_flush_display = *display;
  const esp_lcd_dpi_panel_event_callbacks_t sent = {.on_color_trans_done = flush_sent};
  ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_register_event_callbacks(s_panel, &sent, &s_flush_display), TAG, "the end of a transfer to the panel");
  ESP_LOGI(TAG, "the panel keeps refreshing while the flash is written (DSI interrupt safe with the caches off)");
#endif
  return ESP_OK;
}

// ---- I2C and touch ----
i2c_master_bus_handle_t board_i2c_bus(void) { return s_i2c; }

esp_err_t board_i2c_start(void) {
  const i2c_master_bus_config_t config = {
      .i2c_port = I2C_NUM_0, .sda_io_num = BOARD_PIN_I2C_SDA, .scl_io_num = BOARD_PIN_I2C_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true};
  return i2c_new_master_bus(&config, &s_i2c);
}
esp_err_t board_touch_start(lv_display_t* display, int* address) {
  if (s_i2c == NULL || display == NULL) return ESP_ERR_INVALID_STATE;
  int found = 0;
  if (i2c_master_probe(s_i2c, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS, 50) == ESP_OK) found = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS;
  else if (i2c_master_probe(s_i2c, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP, 50) == ESP_OK) found = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP;
  if (found == 0) {
    ESP_LOGW(TAG, "touch: no GT911 at 0x5D or 0x14");
    return ESP_ERR_NOT_FOUND;
  }
  esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
  io_config.dev_addr = (uint32_t)found;
  io_config.scl_speed_hz = 400000;
  esp_lcd_panel_io_handle_t io = NULL;
  ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c, &io_config, &io), TAG, "the touch channel");
  const esp_lcd_touch_config_t config = {
      .x_max = CONFIG_SYNWAVE_TOUCH_WIDTH,
      .y_max = CONFIG_SYNWAVE_TOUCH_HEIGHT,
      .rst_gpio_num = CONFIG_SYNWAVE_TOUCH_RST_GPIO,
      .int_gpio_num = CONFIG_SYNWAVE_TOUCH_INT_GPIO,
      .flags = {
#ifdef CONFIG_SYNWAVE_TOUCH_SWAP_XY
          .swap_xy = 1,
#endif
#ifdef CONFIG_SYNWAVE_TOUCH_MIRROR_X
          .mirror_x = 1,
#endif
#ifdef CONFIG_SYNWAVE_TOUCH_MIRROR_Y
          .mirror_y = 1,
#endif
      },
  };
  esp_lcd_touch_handle_t touch = NULL;
  ESP_RETURN_ON_ERROR(esp_lcd_touch_new_i2c_gt911(io, &config, &touch), TAG, "the touch controller");
  const lvgl_port_touch_cfg_t port = {.disp = display, .handle = touch};
  if (lvgl_port_add_touch(&port) == NULL) return ESP_FAIL;
  *address = found;
  ESP_LOGI(TAG, "touch: GT911 at 0x%02X, set up for %d x %d", found, CONFIG_SYNWAVE_TOUCH_WIDTH, CONFIG_SYNWAVE_TOUCH_HEIGHT);
  return ESP_OK;
}

// ---- cable network ----
static void set_address(const char* text) {
  portENTER_CRITICAL(&s_lock);
  strlcpy(s_address, text, sizeof s_address);
  portEXIT_CRITICAL(&s_lock);
}

static char s_fixed_address[20];   // "" with DHCP

// Stops the DHCP client of an interface and gives it the fixed address. The DNS server is the one given or, without one, the gateway.
static esp_err_t apply_fixed(esp_netif_t* netif, const board_static_ip_t* fixed) {
  esp_netif_ip_info_t info = {0};
  if (fixed->ip == NULL || fixed->mask == NULL || esp_netif_str_to_ip4(fixed->ip, &info.ip) != ESP_OK || esp_netif_str_to_ip4(fixed->mask, &info.netmask) != ESP_OK) return ESP_ERR_INVALID_ARG;
  if (fixed->gateway != NULL && fixed->gateway[0] != '\0' && esp_netif_str_to_ip4(fixed->gateway, &info.gw) != ESP_OK) return ESP_ERR_INVALID_ARG;
  const esp_err_t stopped = esp_netif_dhcpc_stop(netif);
  if (stopped != ESP_OK && stopped != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) return stopped;
  ESP_RETURN_ON_ERROR(esp_netif_set_ip_info(netif, &info), TAG, "the fixed address");
  esp_netif_dns_info_t dns = {0};
  dns.ip.type = ESP_IPADDR_TYPE_V4;
  const char* server = fixed->dns != NULL && fixed->dns[0] != '\0' ? fixed->dns : fixed->gateway;
  if (server != NULL && server[0] != '\0' && esp_netif_str_to_ip4(server, &dns.ip.u_addr.ip4) == ESP_OK) esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns);
  strlcpy(s_fixed_address, fixed->ip, sizeof s_fixed_address);
  return ESP_OK;
}

static void on_eth_event(void* arg, esp_event_base_t base, int32_t id, void* data) {
  (void)arg;
  (void)base;
  (void)data;
  if (id == ETHERNET_EVENT_CONNECTED) {
    s_link = true;
    if (s_fixed_address[0] != '\0') set_address(s_fixed_address);   // a fixed address needs no lease to be there
    ESP_LOGI(TAG, "ethernet: cable connected");
  } else if (id == ETHERNET_EVENT_DISCONNECTED) {
    s_link = false;
    set_address("");
    ESP_LOGI(TAG, "ethernet: cable removed");
  }
}

static void on_ip_event(void* arg, esp_event_base_t base, int32_t id, void* data) {
  (void)arg;
  (void)base;
  if (id != IP_EVENT_ETH_GOT_IP) return;
  const ip_event_got_ip_t* event = (const ip_event_got_ip_t*)data;
  char text[20];
  snprintf(text, sizeof text, IPSTR, IP2STR(&event->ip_info.ip));
  set_address(text);
  ESP_LOGI(TAG, "ethernet: address %s", text);
}

esp_err_t board_ethernet_start(const board_static_ip_t* fixed) {
#if CONFIG_SYNWAVE_ETHERNET
  ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "the network layer");
  ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "the event loop");
  const esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
  esp_netif_t* netif = esp_netif_new(&netif_config);
  if (netif == NULL) return ESP_ERR_NO_MEM;

  eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
  eth_esp32_emac_config_t emac = ETH_ESP32_EMAC_DEFAULT_CONFIG();
  emac.smi_gpio.mdc_num = BOARD_PIN_ETH_MDC;
  emac.smi_gpio.mdio_num = BOARD_PIN_ETH_MDIO;
  emac.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
  emac.clock_config.rmii.clock_gpio = BOARD_PIN_ETH_REF_CLK;
  esp_eth_mac_t* mac = esp_eth_mac_new_esp32(&emac, &mac_config);
  eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
  phy_config.phy_addr = BOARD_ETH_PHY_ADDR;
  phy_config.reset_gpio_num = BOARD_PIN_ETH_PHY_RST;
  esp_eth_phy_t* phy = esp_eth_phy_new_ip101(&phy_config);
  if (mac == NULL || phy == NULL) return ESP_FAIL;

  const esp_eth_config_t config = ETH_DEFAULT_CONFIG(mac, phy);
  esp_eth_handle_t handle = NULL;
  ESP_RETURN_ON_ERROR(esp_eth_driver_install(&config, &handle), TAG, "the IP101 (no answer from the PHY?)");
  ESP_RETURN_ON_ERROR(esp_netif_attach(netif, esp_eth_new_netif_glue(handle)), TAG, "the network interface");
  if (fixed != NULL) {
    const esp_err_t error = apply_fixed(netif, fixed);
    if (error != ESP_OK) {
      ESP_LOGW(TAG, "ethernet: the fixed address was not applied (%s), DHCP is used", esp_err_to_name(error));
      s_fixed_address[0] = '\0';
      esp_netif_dhcpc_start(netif);
    } else {
      ESP_LOGI(TAG, "ethernet: fixed address %s", s_fixed_address);
    }
  }
  ESP_RETURN_ON_ERROR(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, on_eth_event, NULL), TAG, "the cable events");
  ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, on_ip_event, NULL), TAG, "the address events");
  return esp_eth_start(handle);
#else
  return ESP_ERR_NOT_SUPPORTED;
#endif
}

void board_ethernet_address(char* out, size_t size) {
  portENTER_CRITICAL(&s_lock);
  strlcpy(out, s_address, size);
  portEXIT_CRITICAL(&s_lock);
}

void board_ethernet_text(char* out, size_t size) {
  char address[20];
  board_ethernet_address(address, sizeof address);
  if (address[0] != '\0') strlcpy(out, address, size);
  else strlcpy(out, s_link ? "cable, no address" : "no cable", size);
}

#if CONFIG_LV_USE_CUSTOM_MALLOC
// The memory of LVGL (every widget, style and text of the screens) is taken from the external RAM first: the internal one is what the radio, the cable and the display
// transfers need, and many small objects used to fill it. The internal RAM is used only when the external one cannot give the block.
void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void* mem, size_t bytes) {
  (void)mem;
  (void)bytes;
  return NULL;
}
void lv_mem_remove_pool(lv_mem_pool_t pool) { (void)pool; }
void* lv_malloc_core(size_t size) { return heap_caps_malloc_prefer(size, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_DEFAULT); }
void* lv_realloc_core(void* memory, size_t size) { return heap_caps_realloc_prefer(memory, size, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_DEFAULT); }
void lv_free_core(void* memory) { heap_caps_free(memory); }
void lv_mem_monitor_core(lv_mem_monitor_t* monitor) { (void)monitor; }
lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
#endif
