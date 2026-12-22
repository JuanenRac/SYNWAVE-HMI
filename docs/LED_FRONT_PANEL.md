# Front-panel LED control

The rack front carries two narrow WS2812B-2020 strips (about 56 LEDs in total, roughly 39 cm). The HMI powers and drives them: one data line from the display, a 3.3 V to 5 V level shifter in front of the strips, and a 5 V supply.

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
| `led.max_current_ma` | 500 | 1..1000 | hard limit of the estimated current |
| `led.data_gpio` | 4 | 0..54 | data pin |

The estimate counts about 20 mA per colour channel at full level plus about 1 mA per LED when idle, rounded up. Brightness is applied first; then, if the estimate is still above `led.max_current_ma`, the whole frame is scaled down until it fits. If the idle current alone is above the limit, every LED is switched off and the frame is flagged as over budget. The limit always wins over the brightness.

## Wiring (to be checked on the real display)

- Data: GPIO4, pin 13 of the 26-pin expansion header JP1 of the Guition JC1060P470C display (read from its schematic).
- Level shifter 3.3 V to 5 V between GPIO4 and the first LED (the data of a WS2812B needs about 0.7 of its supply voltage).
- 5 V: pin 1 of J4 or J5 (the 5 V input rail of the display, ground on pin 4), or an external supply with a common ground. JP1 itself only carries 3.3 V and the battery rail, not 5 V.
- Add a 330 to 470 ohm resistor in series with the data line and a bulk capacitor across the strip supply.

## Pending

- The ESP32-P4 driver (RMT or SPI timing for WS2812B) is not written: only the abstract driver and the simulator exist.
- Check on the real display that the 5 V rail can feed the strips at the configured limit, and the signal quality through the level shifter.
- The link between the equipment state in the server and the panel state (RF mute, alarm) is not wired yet.
