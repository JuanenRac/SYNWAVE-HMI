# USB link between the display and the compute module

**Draft.** It may still change. Tested on a PC with a simulated port only: no display, compute module or SYNWAVE hardware has run it.

One USB cable, the native port of the ESP32-P4. The display shows and asks; the compute module decides.

Code: `core/protocol.hpp`, `core/panel_link.hpp`, `core/panel_app.hpp`, `core/state_report.hpp` and `main/app_main.cpp` for the display; `core/link/` for the service, its sample configuration and its `udev` rule.

## Frame

| Part | Bytes | Content |
|---|---:|---|
| Version | 1 | 1 |
| Type | 1 | see below |
| Sequence | 2 | one counter for each direction |
| Command identifier | 4 | 0 when it is not a command |
| Payload | 0 to 4096 | JSON |
| CRC-32C | 4 | of everything before it |

Little-endian, COBS encoded, frames separated by a `00` byte. Anything that does not decode (boot text, a cut or damaged frame) is dropped.

## Messages

| Type | Number | Direction | Payload |
|---|---:|---|---|
| `HELLO` | 1 | display to module | empty; sent every second until answered |
| `HELLO_ACK` | 2 | module to display | `{"protocol":1}`, followed by the whole state |
| `PING` / `PONG` | 3 / 4 | both | empty; one heartbeat every second |
| `STATE` | 5 | module to display | `state`, `rf`, `alarm`, `mute_requested`, `age_ms` and, when the server says it, `commissioned` (whether the equipment was ever set up) and the pair `fm_on` and `dab_on` (whether an FM or a DAB channel is switched on; both or neither, and a display that gets neither offers every page); optionally `equipment`, the `data` of `GET /api/v1/equipment` (`source`, `purpose`, `dac_module`, `power_model`, `features`, `setting_groups`), without which everything is available; on change and every second |
| `COMMAND` | 6 | display to module | `{"action":"mute"}` |
| `COMMAND_RESULT` | 7 | module to display | `status` (`accepted`, `in_progress`, `completed`, `rejected`, `failed`) and `reason` |
| `VIEW` | 8 | display to module | `{"view":"alarms","item":null}`: the list the open page shows; `none` when it shows none |
| `PAGE_REQ` | 9 | display to module | `{"list":"alarms","offset":0,"limit":8}`; at most 20 rows |
| `PAGE` | 10 | module to display | `list`, `offset`, `total` and `rows`, or `list` and `"error":"unavailable"` |
| `CONFIG` | 11 | module to display, answered by the display | settings of the display; answer `{"version":1,"crc":N,"applied":true}` |
| `LED_STATE` | 12 | display to module | `state`, `color`, `brightness`, `current_ma`, `driver`; every second, only when asked |
| `PHONE_ASK` ... `PHONE_CLOSE` | 36 to 40 | both | paired phones: the pairing window, the list and the bytes of each phone. Offered when `HELLO_ACK` says `"phone":1`; defined in `docs/PHONE_LINK.md` of SYNWAVE-CORE and served by `hmi-bridge` of SYNWAVE-SERVER (`synwave-hmi-link` does not offer them) |

The lists are `stations`, `inputs` and `alarms`, read from the server with the read-only token of the service; there is no list of users or of the audit. A row holds `id`, `title`, `text`, `state`, `chosen` and `level` (0, 1 warning, 2 bad). A `PAGE_REQ` without an answer in 2 s is shown as not available, never as an empty list; the display reads an open list again every 5 s. Both ends drop a message type they do not know.

Other messages (measures, spectrum, login, firmware update, logs) are not defined yet: nothing is written to the equipment over this link but the request to mute.

## Settings of the display and state of the LEDs

The settings belong to the equipment, not to the display. `synwave-hmi-link` takes them from its configuration file and sends `CONFIG` right after `HELLO_ACK` and the state, for example:

```json
{"version":1,"crc":123,"led":{"enabled":true,"brightness":64,"max_current_ma":400,"report":true},"session_idle_s":300}
```

`crc` is the CRC-32C of the text `enabled;brightness;max_current_ma;report;session_idle_s` (booleans as 1 and 0, `session_idle_s` 0 when it is not sent). It names the set of settings, on top of the CRC of the frame. With another version, a value out of range or another CRC the display changes nothing and answers `applied: false`. Without an answer the service sends it again every second, five times at most: an older display drops it.

| Key of `hmi-link.conf` | Factory value | Meaning |
|---|---|---|
| `panel.config` | 1 | 0: no settings are sent and no `LED_STATE` asked for |
| `panel.session_idle_s` | 0 | lock time of the screen, 60 to 1800 s; 0 is not sent. The shorter of this and the one of the server applies |
| `led.enabled`, `led.brightness`, `led.max_current_ma` | 1, 64, 400 | front LEDs; the current limit is never above 400 mA |
| `led.report` | 1 | ask the display for `LED_STATE` |

The display keeps the last settings while it is powered, also without a link. `LED_STATE` is what the display believes it shows: `state` (`standby`, `transmitting`, `rf_muted`, `alarm`, `unknown`), `color` (`white`, `silver`, `red`, `off`), the brightness applied, the estimated current and `driver`. The firmware has no LED strip driver yet, so a real display says `driver: false`, `color: off` and no current. `synwave-hmi-link` writes changes to its journal; comparing the current with a measurement of the carrier board is not done here.

## The device name

`core/link/99-synwave-hmi.rules` gives the display the name `/dev/synwave-hmi` by vendor, product and physical USB port. As shipped it matches no device: `python3 tools/make_udev_rule.py --out 99-synwave-hmi.rules` writes it with the port where the display is plugged in (or `--port` with the `ID_PATH` of `udevadm info`), and you copy it to `/etc/udev/rules.d/`. Not tried on a compute module.

## Rules

* 3 s without a frame: the link is lost. The display forgets the state, offers no orders and the service opens the port again, waiting 1 to 30 s.
* A mute is one order with a new identifier. A repeated identifier in the same session gets the same result and does nothing more. Without an answer it stays unconfirmed; it is never sent again after a reconnection.
* The mute goes from the service to the supervisor, not through the server ([proposed interface](SUPERVISOR_INTERFACE.md)). No supervisor serves it yet, so without `supervisor.socket` `synwave-hmi-link` answers `failed`: use the physical button.
* The display never waits to write: without a reader the bytes are dropped. Bytes already in the USB driver when the cable is lost may still be delivered when the port is opened again; the only order there can be among them is a mute.
* With another protocol version only the greeting, the state and the mute work.

## The firmware

It opens the native USB port (USB Serial/JTAG), greets, answers the heartbeat and follows the received state. There is no screen or LED strip driver and no mute button yet: each change of link, state or order result is written to the console on UART0. Compiled in CI only.

## What the LEDs show

Priority: unknown, alarm, RF mute, transmitting, standby.

| Received | Shown |
|---|---|
| No link, no readable state, or data older than 3 s (age in the message plus time since it arrived) | Unknown |
| A state other than the four below (start-up, configuration, arming request, recovery), or an unknown alarm value | Unknown |
| `FAULT_LATCHED`, alarm `ERROR` or `CRITICAL`, or RF `FAULT-MUTED` | Alarm |
| RF not read, or RF `ACTIVE` in a state other than `TX_ACTIVE` | Unknown |
| `ARMED_MUTED`, or `TX_ACTIVE` with a mute requested or the RF `MUTED` | RF mute |
| `TX_ACTIVE` with the RF `ACTIVE` | Transmitting |
| `DISARMED_READY` with the RF `MUTED` | Standby |

## State taken from SYNWAVE-SERVER

`synwave-hmi-link` reads `/api/v1/system`, `/api/v1/telemetry` and `/api/v1/alarms` of the server of the same computer, with the token of a user that may read. The age is that of the oldest reading. `STOPPED` with a healthy subsystem is read as `DISARMED_READY`; `READY_MUTED` as `ARMED_MUTED`, the more cautious of the two things it may mean; `STOPPING` as `TX_ACTIVE`. A missing or unknown answer is `UNKNOWN`.
