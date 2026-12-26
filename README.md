<!-- =============================================================================
SYNWAVE-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/SYNWAVE_BANNER.svg" alt="SYNWAVE-HMI banner" width="100%">
</p>

# SYNWAVE-HMI

<p align="center">
  <b>English</b> |
  <a href="README_spa.md">Español</a> |
  <a href="README_deu.md">Deutsch</a> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

**The local console of the equipment, on an ESP32-P4 touch display.**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.1-D90429.svg" alt="Version: 0.1.1">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**Honest status:** This repository is at an early stage. On a bench, only this has been seen on real hardware: written over USB to a 7 inch ESP32-P4 display, the screen starts, shows its pages and responds. There is no transmitter, FPGA or RF hardware behind it, so no value on the screen is a measurement, and there is no driver for the real LED strips.

---

## 📋 At a glance

| | |
|---|---|
| Version | `0.1.1` |
| Maturity | Functional |
| Stack | C++17, ESP-IDF 5.5 |
| Target | ESP32-P4 touch display |
| License | GPL-3.0-or-later |
| Tests | 37 (`ctest`) |

## 📡 What it is

The local console of the equipment, on an ESP32-P4 touch display.

SYNWAVE is a digital FM (87-108 MHz) and DAB (174-230 MHz) transmitter and exciter project with a low-level RF output for external power amplifiers. These are design targets, not measured figures.

## 🧩 Architecture

<p align="center">
  <img src="images/architecture.svg" alt="Architecture" width="100%">
</p>

It reaches the compute module over a dedicated USB link, the default, or reads SYNWAVE-SERVER over the network. It is not a safety element: a stale value is shown as stale, never as zero or as good.

### The screen

- Without a person signed in, the screen only silences, stops and reads. A person signed in with a PIN changes settings and, only where the server is set for it (off from the factory), arms and then transmits by holding a button. The RF is shown as silenced only when that is confirmed.
- Over the network it uses the token of a user that may read and mute, never an administrator; plain HTTP is refused unless switched on. Wi-Fi password and token are kept in memory that is not encrypted.
- Updates from GitHub or from a package sent to the screen are both off by default, need a person to press Install and accept only a signed, newer image of this project, with rollback.
- Its pages: status, history, transmitter, power, FM and DAB with the RF analyzer, stations, alarms with programme and RDS notices, equipment settings, network, system with a setup assistant, update and settings. The pages that show the server say what it does not report, and nothing is filled in. Installing, restarting, resetting the settings and switching plain HTTP on need a technician code and a confirmation.

`docs/PANEL.md`

## 🔧 What is here today

Firmware for a 7 inch ESP32-P4 display (1024 x 600) with pages for the state, the transmitter, audio, DAB, RDS, alarms, the network, the system, the updates and the settings, five themes and eight languages; a host-tested C++ core with the freshness rule, the front-panel LED control (with a simulator) and the USB link with the compute module (`USB_PROTOCOL.md`). It is compiled in CI and its screens are drawn by a simulator: on real hardware, only this has been seen: written to a display over USB, the display shows it and responds; nothing else has been checked on it, and there is no driver for the real LED strips yet.

The RDS settings, the output level with its timetable and the DAB+ multiplex are also changed from the screen, each kind of change with its own switch in the settings. It needs a person with the permission to configure (a PIN session has none), and the server refuses a level above the licensed limit. Tried with host tests and the simulator only. The network inputs and outputs of the DAB multiplex and the external encoder of a station are set from it too. Its Outputs page shows the 8 FM and 4 DAB outputs, simulated, and switches each one with the technician code and a confirmation.

When there is no data the screen says why (Wi-Fi, address, route, router, name, certificate, token or the server itself). Level meters are segmented stereo meters in dBFS with peak hold, fed by the fast level stream of the server; with no data they stay dark and simulated levels are marked. The RDS page has the four editor profiles, and the screen also shows the EDI reception with its switches, the calibration profile of the RF analyzer and the programs of the server. Host tests and simulator pictures only.

The station window chooses the encoder of each station among those installed and shows what codes it now, and the language of a station is chosen from the whole table of ETSI TS 101 756, in Latin letters. The transmitter page shows the preflight check of the server, condition by condition, read only. An emergency warning (EWS) page is drawn, off as shipped, and SYNWAVE-SERVER has the routes it asks for (simulation only); it has never been tried against a running server.

At start the screen shows the animated SYNWAVE logo with a progress bar that advances only as each step is done. The menu is five buttons (Status, Signal, RF, Alarms, Maintenance), Status has gauges, Signal is a diagram of the signal path and About has the logo as a badge. Pages that belong only to FM or only to DAB follow the profile the factory fixed for the equipment and what is switched on. Over the USB cable it takes its front LED and lock time settings from the computer and reports what its LEDs would show.

## 📸 Screenshots

Drawn by the screen simulator of this repository (`tests/screens`, workflow `Screen pictures (simulator)`): the real interface code run on a computer with made-up data. They are not photographs of a panel; they do not show the screen on a board.

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="Status, with the request to mute the RF" width="70%">
  <br>
  <sub>Status, with the request to mute the RF</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="The question before the request is sent" width="70%">
  <br>
  <sub>The question before the request is sent</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="RF muted, confirmed" width="70%">
  <br>
  <sub>RF muted, confirmed</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="Signal: the chain from the inputs to the two outputs" width="70%">
  <br>
  <sub>Signal: the chain from the inputs to the two outputs</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="Listen and meters at the points of the audio path" width="70%">
  <br>
  <sub>Listen and meters at the points of the audio path</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="Audio processor, FM and DAB apart" width="70%">
  <br>
  <sub>Audio processor, FM and DAB apart</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="Clock: time zone and source of the time" width="70%">
  <br>
  <sub>Clock: time zone and source of the time</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="Settings on the memory card" width="70%">
  <br>
  <sub>Settings on the memory card</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="Transmitter" width="70%">
  <br>
  <sub>Transmitter</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="Armed, still muted: hold to transmit" width="70%">
  <br>
  <sub>Armed, still muted: hold to transmit</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="History of a reading" width="70%">
  <br>
  <sub>History of a reading</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="Power amplifier: every reading by instance" width="70%">
  <br>
  <sub>Power amplifier: every reading by instance</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="Power supplies and consumption" width="70%">
  <br>
  <sub>Power supplies and consumption</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM: the signal" width="70%">
  <br>
  <sub>FM: the signal</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM: audio input" width="70%">
  <br>
  <sub>FM: audio input</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM: the RDS on air" width="70%">
  <br>
  <sub>FM: the RDS on air</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="DAB multiplex" width="70%">
  <br>
  <sub>DAB multiplex</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB: the services" width="70%">
  <br>
  <sub>DAB: the services</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB: ETI, EDI and TIST outputs" width="70%">
  <br>
  <sub>DAB: ETI, EDI and TIST outputs</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB: EDI reception and its switches" width="70%">
  <br>
  <sub>DAB: EDI reception and its switches</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="Stations and their audio inputs" width="70%">
  <br>
  <sub>Stations and their audio inputs</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="All the outputs, each switched with confirmation" width="70%">
  <br>
  <sub>All the outputs, each switched with confirmation</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="RDS profiles and the station name" width="70%">
  <br>
  <sub>RDS profiles and the station name</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="Output level, under the licensed ceiling" width="70%">
  <br>
  <sub>Output level, under the licensed ceiling</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="Signing in with a user name and a PIN" width="70%">
  <br>
  <sub>Signing in with a user name and a PIN</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="Alarms and history" width="70%">
  <br>
  <sub>Alarms and history</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="Acknowledging and clearing, signed in" width="70%">
  <br>
  <sub>Acknowledging and clearing, signed in</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="RF analyzer (simulated)" width="70%">
  <br>
  <sub>RF analyzer (simulated)</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="Equipment settings, the RDS group" width="70%">
  <br>
  <sub>Equipment settings, the RDS group</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="The question before the last change is undone" width="70%">
  <br>
  <sub>The question before the last change is undone</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="Network" width="70%">
  <br>
  <sub>Network</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="Source of the data and server" width="70%">
  <br>
  <sub>Source of the data and server</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="System, with the protected actions" width="70%">
  <br>
  <sub>System, with the protected actions</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="The technician code before a protected action" width="70%">
  <br>
  <sub>The technician code before a protected action</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="Language, theme and brightness" width="70%">
  <br>
  <sub>Language, theme and brightness</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="Updates" width="70%">
  <br>
  <sub>Updates</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Status in the Silver theme" width="70%">
  <br>
  <sub>Status in the Silver theme</sub>
</p>

## 📊 Project status

| Item | State |
|---|---|
| Structure, tests and CI | 🟡 |
| Features | 🟡 |
| Validation on real hardware | 🟡 |

🟡 started, 💡 planned, 🔴 not done.

## 📂 Repository structure

```text
SYNWAVE-HMI/
├── .github/
│       # Workflows and templates
├── core/
│       # Host-tested core
├── docs/
│       # Documentation and figure sources
├── images/
│       # Banner, icon and figures
├── main/
│       # Firmware application
├── tests/
│       # Tests
├── tools/
│       # Repository tools and validator
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # This document in eight languages
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # Contribution, conduct, security and support
├── .gitattributes, .gitignore
│       # Git settings
├── CMakeLists.txt, sdkconfig.defaults
│       # Build configuration
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # Build, test and run launchers
├── CHANGELOG.md
│       # Change history
├── LICENSE
│       # License text
└── synwave.project.json
        # Project manifest
```

<p align="center">
  <img src="images/repository-structure.svg" alt="Repository structure" width="100%">
</p>

## 🚀 Getting started

Check the repository, then build and test it. Builds also run in GitHub Actions.

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ Safety

Nothing transmits by default. Arming is separate from configuring, the independent hardware RF inhibit has the last word, and a stale or missing value is unknown, never good. Transmitting requires a licence in most countries.

## 🔗 Related repositories

**SYNWAVE** is made of independent repositories. Each one has its own version, its own tests and its own README; this is the whole family:

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - The shared model of SYNWAVE: the contracts and definitions the other repositories build on.
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - The public documentation of SYNWAVE and the tools that draw the brand and write the README files of every repository.
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - The server of SYNWAVE: the single point that clients talk to for API, state and orchestration.
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - The web application to configure and operate SYNWAVE from a computer.
* **SYNWAVE-HMI** (this repository) - The local console of the equipment, on an ESP32-P4 touch display.
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - A panel of its own for the bench or the wall: a 10.1 inch ESP32-P4 touch screen that works on its own and reaches the server over Ethernet or Wi-Fi.
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - The Android application to supervise and control SYNWAVE from a phone or tablet.
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - The iPhone application to supervise and control SYNWAVE, a port of the Android one.
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - The Wear OS application for alerts and a short status summary on the wrist.
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - Media ingest: sources, buffers, resampling and metadata before encoding.
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - The encoding engines of SYNWAVE, developed by the project.
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - Multiplexing per broadcast standard, for FM and DAB.
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - Scheduling and coordination of the services on air: profiles, continuity and failover.
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - The boundary between the services and the hardware: abstraction, drivers and supervision.
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - The FPGA design: the real-time part of the signal path and its hardware guards.
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - RF control: profiles, permission to transmit, calibration data and telemetry.
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - Acquisition and measurement on a coupled sample of the output signal.
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - The design files of the carrier board: converters, clocks, low-level RF and interlock.
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - The design of separate FM and DAB power amplifier stages with their filters and cooling.
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - The design of the power supplies, DC distribution, protections and power-up order.
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - The firmware of the controllers inside the modules: amplifier pallets, supplies and auxiliary supervisor.
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - The Linux image of the compute module, with its services, updates and recovery.
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - Delivery: packaging, signing, component lists, deployment and rollback.
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - Developer tools: validators, diagnostics, log analysis and laboratory helpers.
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - Simulators, conformance vectors and test benches for the whole ecosystem.
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - Client libraries for programs that use the public API of SYNWAVE.
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - Finds, installs and updates the SYNWAVE repositories on a computer, one project at a time, from the command line or a window in eight languages.

## 👤 Author

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 License

See [LICENSE](LICENSE) (GPL-3.0-or-later).
