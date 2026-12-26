# Front-panel LED control

The rack front carries two narrow WS2812B-2020 strips (about 56 LEDs in total, roughly 39 cm). The display drives them: one data line, a 3.3 V to 5 V level shifter in front of the strips, and a 5 V supply of their own from the carrier board, separate from the USB cable that feeds the display. The strips only inform: they are not part of the RF cut-off.

Two further LEDs, FAULT and RF, are wired to the safety circuit of the carrier board with no microcontroller in between. No software, this one included, drives them.

Status: simulator only (`evidence` is `simulator`). Nothing here has run on real hardware.

## Modules (`core/`)

| File | Content |
|---|---|
| `led_config.hpp` | `LedConfig` and `parse_led_config`: key=value text, every value range-checked, invalid lines counted and ignored. |
| `led_effects.hpp` | Equipment state to colour and pattern, `render_frame`, `estimate_current_ma` and the current limiter. |
| `led_driver.hpp` | Abstract `LedDriver`, `LedSimulator` (host), `LedController` (sends only changed frames, retries after a failed send) and `encode_grb`. |

## State to look

Colours are the SYNWAVE ones: white, silver, red and black (LED off).

| State | Look |
|---|---|
| Transmitting | solid white |
| RF mute | silver, slow breathing (3 s) |
| Alarm | red, blinking (0.5 s) |
| Standby | solid silver |
| Unknown (no value or a stale one) | one silver LED running along the strips; never drawn as a healthy state |

## Limits

The sample file is `docs/led.conf`; every key has a conservative default.

| Key | Default | Range | Meaning |
|---|---|---|---|
| `led.enabled` | 1 | 0, 1 | 0 keeps all LEDs off |
| `led.count` | 56 | 1..256 | LEDs on both strips |
| `led.brightness` | 64 | 0..255 | global brightness |
| `led.max_current_ma` | 400 | 1..400 | hard limit of the estimated current |
| `led.data_gpio` | 4 | 0..54 except 24 and 25 (USB port) | data pin |

The estimate counts about 20 mA per colour channel at full level plus about 1 mA per LED when idle, rounded up. Brightness is applied first; then, if the estimate is still above `led.max_current_ma`, the whole frame is scaled down until it fits. If the idle current alone is above the limit, every LED is switched off and the frame is flagged as over budget. The limit always wins over the brightness.

## Wiring (to be checked on the real display)

- Data: GPIO4, pin 13 of the 26-pin expansion header JP1 of the Guition JC1060P470C display (read from its schematic).
- Level shifter 3.3 V to 5 V between GPIO4 and the first LED (the data of a WS2812B needs about 0.7 of its supply voltage).
- 5 V: the output of the carrier board for the strips, with a ground common with the display. Not the 5 V of the USB cable of the display, and not JP1, which only carries 3.3 V and the battery rail.
- Add a 330 to 470 ohm resistor in series with the data line and a bulk capacitor across the strip supply.

## Pending

- The ESP32-P4 driver (RMT or SPI timing for WS2812B) is not written: only the abstract driver and the simulator exist.
- The carrier board output that feeds the strips is not designed yet. Check the current at the configured limit and the signal quality through the level shifter on real hardware.
- The state received over the USB link is turned into the panel state by `core/state_report.hpp` (see [USB_PROTOCOL.md](USB_PROTOCOL.md)). The equipment can give the display `led.enabled`, `led.brightness` and `led.max_current_ma` over that link (`CONFIG`) and ask what the strips show (`LED_STATE`); without the driver nothing is lit and the display says so.
