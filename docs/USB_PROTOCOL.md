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
| `STATE` | 5 | module to display | `state`, `rf`, `alarm`, `mute_requested`, `age_ms` and, when the server says it, `commissioned` (whether the equipment was ever set up); on change and every second |
| `COMMAND` | 6 | display to module | `{"action":"mute"}` |
| `COMMAND_RESULT` | 7 | module to display | `status` (`accepted`, `in_progress`, `completed`, `rejected`, `failed`) and `reason` |
| `VIEW` | 8 | display to module | `{"view":"alarms","item":null}`: the list the open page shows; `none` when it shows none |
| `PAGE_REQ` | 9 | display to module | `{"list":"alarms","offset":0,"limit":8}`; at most 20 rows |
| `PAGE` | 10 | module to display | `list`, `offset`, `total` and `rows`, or `list` and `"error":"unavailable"` |

The lists are `stations`, `inputs` and `alarms`, read from the server with the read-only token of the service; there is no list of users or of the audit. A row holds `id`, `title`, `text`, `state`, `chosen` and `level` (0, 1 warning, 2 bad). A `PAGE_REQ` without an answer in 2 s is shown as not available, never as an empty list; the display reads an open list again every 5 s. Both ends drop a message type they do not know.

Other messages (measures, spectrum, login, firmware update, logs) are not defined yet: nothing is written to the equipment over this link but the request to mute.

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
