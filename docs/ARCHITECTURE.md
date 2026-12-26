# SYNWAVE-HMI architecture

The local console of the equipment, on an ESP32-P4 touch display.

It reaches the compute module over a dedicated USB link, the default, or reads SYNWAVE-SERVER over the network. It is not a safety element: a stale value is shown as stale, never as zero or as good.

Flow: Touch display (ESP32-P4) -> SYNWAVE-HMI (host-tested core) -> Compute module (dedicated USB link).

## The screen

- Without a person signed in, the screen only silences, stops and reads. A person signed in with a PIN changes settings and, only where the server is set for it (off from the factory), arms and then transmits by holding a button. The RF is shown as silenced only when that is confirmed.
- Over the network it uses the token of a user that may read and mute, never an administrator; plain HTTP is refused unless switched on. Wi-Fi password and token are kept in memory that is not encrypted.
- Updates from GitHub or from a package sent to the screen are both off by default, need a person to press Install and accept only a signed, newer image of this project, with rollback.
- Its pages: status, history, transmitter, power, FM and DAB with the RF analyzer, stations, alarms with programme and RDS notices, equipment settings, network, system with a setup assistant, update and settings. The pages that show the server say what it does not report, and nothing is filled in. Installing, restarting, resetting the settings and switching plain HTTP on need a technician code and a confirmation.

`docs/PANEL.md`

## Today

Firmware for a 7 inch ESP32-P4 display (1024 x 600) with pages for the state, the transmitter, audio, DAB, RDS, alarms, the network, the system, the updates and the settings, five themes and eight languages; a host-tested C++ core with the freshness rule, the front-panel LED control (with a simulator) and the USB link with the compute module (`USB_PROTOCOL.md`). It is compiled in CI and its screens are drawn by a simulator: on real hardware, only this has been seen: written to a display over USB, the display shows it and responds; nothing else has been checked on it, and there is no driver for the real LED strips yet.

The RDS settings, the output level with its timetable and the DAB+ multiplex are also changed from the screen, each kind of change with its own switch in the settings. It needs a person with the permission to configure (a PIN session has none), and the server refuses a level above the licensed limit. Tried with host tests and the simulator only. The network inputs and outputs of the DAB multiplex and the external encoder of a station are set from it too. Its Outputs page shows the 8 FM and 4 DAB outputs, simulated, and switches each one with the technician code and a confirmation.

When there is no data the screen says why (Wi-Fi, address, route, router, name, certificate, token or the server itself). Level meters are segmented stereo meters in dBFS with peak hold, fed by the fast level stream of the server; with no data they stay dark and simulated levels are marked. The RDS page has the four editor profiles, and the screen also shows the EDI reception with its switches, the calibration profile of the RF analyzer and the programs of the server. Host tests and simulator pictures only.

The station window chooses the encoder of each station among those installed and shows what codes it now, and the language of a station is chosen from the whole table of ETSI TS 101 756, in Latin letters. The transmitter page shows the preflight check of the server, condition by condition, read only. An emergency warning (EWS) page is drawn, off as shipped, and SYNWAVE-SERVER has the routes it asks for (simulation only); it has never been tried against a running server.

At start the screen shows the animated SYNWAVE logo with a progress bar that advances only as each step is done. The menu is five buttons (Status, Signal, RF, Alarms, Maintenance), Status has gauges, Signal is a diagram of the signal path and About has the logo as a badge. Pages that belong only to FM or only to DAB follow the profile the factory fixed for the equipment and what is switched on. Over the USB cable it takes its front LED and lock time settings from the computer and reports what its LEDs would show.

![Architecture](../images/architecture.svg)
