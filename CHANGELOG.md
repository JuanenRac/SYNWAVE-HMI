# Changelog

All notable changes to this project are documented here.

## [Unreleased]

## [0.1.1] - Editing from the screen, the audio signal chain, the clock and exFAT cards

- About: the logo reads SYNWAVE HMI and takes the whole frame; the version stays as a line of the data below.
- Simulated data: one yellow S in the top bar, on every page and only while the data is simulated, in place of the words in a corner; holding it shows the words.
- Clock: while there is no time to show, it is asked again every 3 seconds instead of every 30, so that the time shows soon after the source is changed.
- Project manifest: maturity `functional` and evidence `bench`. The notes and the README files say what has been seen on real hardware and what is still simulated.
- README: screen pictures taken again from the current simulator, with new ones of the signal chain, listening and meters, the audio processor, the clock and the memory card.
- File system of the memory card: sizes are multiplied in the type they are stored in.
- Memory card: exFAT cards (64 GB and larger, as they come) are read, with a copy of the FatFs component of ESP-IDF 5.5.5 that has it on; the firmware does not compile without it. The screen says apart: no card, a format that is not supported, and a card that cannot be read. Eight languages. Not tried on a board.
- Clock: the time of the computer reaches the screen. The answer of the server comes inside the envelope of the API and the screen read it at the top, so the corner kept the double arrow and the list of time zones was empty, over USB and over the network.
- Signal page: the block before the amplifier is the modulator, with its bands and carriers; with FM and DAB together each has its amplifier and its output; the RDS block is the MUX Stereo with RDS, or RDS/RDS2 when the RDS2 carriers are on, and carries the RDS symbol (RDS symbol © EBU and BBC). Eight languages. Simulator only.
- Signs on the buttons of the screen. Everyday actions (cancel, save, edit, add, delete, turn on and off, previous, next, search) show a sign alone, and a finger held on it shows its words, in the eight languages, without giving the order. What stops, restarts, removes something kept or changes what goes on air keeps its words beside the sign and its confirmation. The state of the equipment on the top bar has a shape of its own besides its colour. Simulator pictures only; not tried on a display.
- Clock: the source of the time is chosen, internet (NTP) or the time of the computer, which is shown with a small sign when the computer has not synchronised it.

## [0.1.0] - Every page over the USB link, the clock, the audio processor and listening, memory card and phone pairing

- Clock in the top right corner, in the time zone chosen on the screen (IANA zones, summer time followed; the zone of the computer as shipped), with internet time on or off and its time server. The computer gives the time over the link; with no time that can be trusted the screen shows a sign instead of a time.
- The cable network of the display is off as shipped (`CONFIG_SYNWAVE_ETHERNET`): the screen built into the equipment uses the USB cable or Wi-Fi, and it no longer offers the network cable. The code stays for a panel of its own on the network.
- RDS page: a fifth profile, **rds2**, which shows what complete shows and the plan of the RDS2 carriers (on or off and the level of each of the three), changed from the screen like the rest of RDS; the other four hide it. The plan is kept by the server and sent to no encoder. With a server that does not take the profile, the choice lasts for the session. Eight languages. Host tests and simulator pictures only; not tried on a display.
- Settings on the microSD card of the display: a section at the end of **Settings** writes them to `synwave-settings.json` and reads them back. The card and the passwords are both off from the factory. Without the passwords the file holds no secret; with them, the Wi-Fi password and the token are encrypted with a passphrase typed each time (PBKDF2-HMAC-SHA256 and ChaCha20-Poly1305). The technician code, a PIN and the accepted certificate are never written. A file that is damaged, of another version or of another kind of equipment changes nothing; a good one is shown change by change and applied only after a confirmation. A file can switch a protection on, never off. Eight languages. Host tests and simulator pictures only; not tried on a display or with a card.
- Listen and meters page, opened from Signal: peak and RMS levels at the stream, encoder and processor points, and one point at a time heard on the loudspeaker of the display over the USB link (messages 45 to 47; off as shipped in the server, volume held down). Input, output or both chosen with icon buttons, also on the processor page, where saving a preset is now an icon. Eight languages. Not tried on a display.
- Audio processor page, opened from Signal: FM and DAB apart, one unit for each channel, with the name of the processor being changed, on and off, bypass, presets (FM, saving the settings under a name), input and output meters, loudness, gain reduction, spectrum, MPX and the settings of each stage; a stage is marked only while it changes the sound. Every change is confirmed and needs the permission to change the programme. Works over the USB link and the network. Simulation only: the settings are not sent to the processor yet.
- Top bar: the text of the link is an icon (USB or network) in the colour of its state, and the request to mute is a large crossed speaker that fills in once the RF is silenced; it still asks first. Simulator pictures only.
- Every page works over the USB cable to the compute module, reading and writing, with the permissions, PIN sign in and confirmations of the server, and the level meters live. No server address nor access token is asked for while the data source is the USB link, and pages without data say why. Needs `hmi-bridge` of SYNWAVE-SERVER with `SYNWAVE_HMI_API=1`. Tests on a PC only.
- The port has its own task, with larger buffers, so that long answers are not lost while the screen draws.
- About: the equipment card shows every line (power model, server, server version, health); without a value, a dash and why.
- Pairing of phones over the Wi-Fi of the display, off as shipped: a Phones page in the settings (with the technician code where one is set) switches the access on, shows a QR that pairs one phone during two minutes and lists the paired phones, each removable. The screen only carries the encrypted bytes between the phone and the computer over the USB link (messages 36 to 40) and keeps no key; needs `hmi-bridge` of SYNWAVE-SERVER with phones switched on, and a compatible firmware in the ESP32-C6. Eight languages. Host tests and simulator pictures only; not tried on a display, a radio or a phone.

## [0.0.9] - Animated splash, visual menu, factory mode and a fix of a boot loop

- The splash is the animated SYNWAVE logo, drawn in layers: flowing lines, radio arcs, glow, pulse of the ring and shine over the name, with the loading bar below. It looks the same with every theme and stays at least 3 s. About shows the logo as a badge. The layers are kept compressed in the program and unpacked into the external RAM. Simulator pictures only; not tried on a display.
- Start of the screen: a splash with a progress bar that advances only as each step of the start is done.
- Menu: five large buttons on the left (Status, Signal, RF, Alarms, Maintenance) in place of the list; Signal is a diagram of the signal path whose blocks open their pages. No page was removed.
- Status page with gauges, FM audio meters and a chart of the forward power, with all the readings one press away; new About page; icons on the stop and mute buttons.
- Pages that belong only to FM or only to DAB follow what is switched on (server, or `fm_on` and `dab_on` of `STATE` over the USB link) after the factory profile of the equipment (`GET /api/v1/equipment`, or `equipment` in `STATE`; none: everything); "Show all" brings them back, and an alarm that names one keeps its button to it. `synwave-hmi-link` sends these fields. Host tests and simulator pictures only; not tried on a display.
- Simulated data is said once, by a notice in the bottom right corner of every page, instead of beside each card and reading.
- Loudness leveller of the streaming stations: the one of the multiplex and that of each station are chosen on the screen (SYNWAVE, FFmpeg loudnorm or the general one), each card says what levels it now, and the alarm of a chosen leveller that is not installed is shown. Offered only where the station service has the choice; eight languages.
- USB link, `CONFIG` (display settings from the equipment): after the greeting `synwave-hmi-link` gives the display the front LED settings (on or off, brightness, current limit of at most 400 mA) and, only if set, the lock time of the screen; the display checks the version and CRC and answers whether it applied them. Set in `hmi-link.conf`; `panel.config=0` turns it off. An older display drops it.
- USB link, `LED_STATE`: the display says every second what its front LEDs show (state, colour, brightness, estimated current), when asked (`led.report`). The firmware has no LED strip driver yet and says so (`driver: false`, nothing lit). The current is not compared with any measurement.
- The `udev` rule of the display is now tied to one physical USB port as well as to vendor and product. The shipped file matches nothing until `tools/make_udev_rule.py` writes it with the port of the computer: an installation that copied the old file has to write it again.
- Fixed: the display restarted over and over at start. The main task ran out of stack before the screen was up; it now has 24 KB and the server task 16 KB. The firmware build checks the stack frames of both tasks.
- The notes of the emergency warning say that SYNWAVE-SERVER now has its routes, and no longer name an area the server does not set.
- README files and architecture page (eight languages) brought up to date with what is merged. CodeQL action of the shared workflow brought up to date.
- README files, architecture page (eight languages) and the panel notes brought up to date: the splash, the five-button menu, the equipment profile, the settings over USB, the emergency warning routes of the server and what has been seen on a display.

## [0.0.8] - Encoder and language of each station, preflight and emergency warning screen

- Screen pictures of the README taken again from the current screen simulator (all values simulated), with new ones of reception, stations, outputs, RDS profiles, output level and sign-in.

- When there is no data the screen says why instead of only "no answer": no Wi-Fi network, network not seen or password refused, no address, no route to the server, a silent router, a name that is not found, a server that does not take the connection, a certificate that is not the confirmed one, a refused token, a role that may not read, or an error of the server.
- Level meters are redrawn as segmented stereo meters in dBFS (-60 to 0, green, amber and red zones) with fast attack, 20 dB/s fall and peak hold; with no data they stay dark, and simulated levels are marked. They are fed by the fast level stream of the server (`/api/levels/stream`) where it has one; the stream can be switched off in Settings. The FM deviation bar moves smoothly.
- RDS page: selector of the four editor profiles (basic, intermediate, advanced, complete), kept by the server for each person; the tabs follow it.
- DAB outputs tab: EDI reception of the server with its services and switches (multicast, announcements, labels, PCM), each change confirmed. RF analyzer: the level calibration profile. System page: the programs of the server with their memory and processor use.
- Eight languages. Needs a SYNWAVE-SERVER with these routes. Host tests and simulator pictures only; not tried on a display.
- Station window: the encoder of each station is chosen among those installed, and each card says what codes it now (station service that publishes its encoders).
- Station language: the whole table of ETSI TS 101 756 (every European language and the international ones), in Latin letters; a code the table does not have is kept as it is.
- Transmitter page: the validation check of the server (preflight), condition by condition. Read only.
- Emergency warning (EWS) from the screen, off as shipped (Settings; turning it on asks for the technician code where one is set): a person signed in with their PIN, or the technician code where the server has no PIN sign in, and a confirmation. The screen asks `GET` and `POST /api/v1/ews` (contract in `docs/EWS.md`); no SYNWAVE-SERVER release has these routes yet, and the screen says so. Simulator only; nothing is transmitted by it.
- System page: author, license and where the source code is.
- The `udev` rule of the USB link shows how to tie the device name to one physical port.

## [0.0.7] - 32 streaming stations and the certificate switch on the screen

- CI: the CodeQL actions are updated to their current revision.
- Up to 32 streaming stations and 32 encoder inputs of one multiplex are shown (16 before), and an answer of the server of up to 256 KiB is taken.
- Streaming stations: the certificate check of `https` addresses is switched for each station, in its window and in the check of an address, with a warning when it is off and for HLS playlists, and the alarm of a bad certificate. Needs a station service that offers it; eight languages.

## [0.0.6] - All outputs, DAB network, RDS and level editing, and RF analyzer screens

- New page "Outputs": the 8 FM stations and 4 DAB multiplexes at once, each switched on or off with the technician code and a confirmation, with the RF off; eight languages. Needs a server with `GET /api/v1/outputs`; tried in the simulator only.
- **RF analyzer screens**: the analyzer tab of the FM and DAB pages is split into parts. New: the spectrum mask with its limit and the measured curve, the constellation with the MER, the impulse response with the echoes beyond the guard interval, the transmitter identification (TII), and the limits that raise alarms, each with its switch and figure, with the parts of the measurement and the simulated faults of the analyzer. Always marked when simulated; levels are relative. A change is sent only after a confirmation and moves nothing on the transmitter. In the eight languages; host tests and simulator pictures only. Needs a SYNWAVE-SERVER with `/api/analyzer/alarms`.
- **Switches in Settings**: the RF analyzer screens (on as shipped; off, nothing of the analyzer is read) and changing the analyzer from the screen, tuner included.
- README (eight languages) and architecture page: what the repository does today and the current number of automated tests.
- CI: a push starts the workflow only on `main`, so a pull request is checked once.

### Changes from the screen

- **DAB network from the screen**: ZeroMQ encoder inputs, live multiplex changes and EDI destinations (UDP or TCP, PFT and FEC) of the multiplex of the streaming stations, and those of the DAB chain under the outputs of the DAB page, with what became of the order. All off as shipped, sent after a question; the chain has its own switch in Settings. In the eight languages; simulator evidence only.
- **External encoder for a station**: chosen in the window of the station (ZeroMQ, TCP or UDP, IPv4 address and port) where the station service takes one; the card shows where it is listened for instead of level meters, and the alarms for ZeroMQ off and a port in use are worded.
- **Refusals with screen PINs on are said on the page**: the server takes none of the multiplex or network changes from a PIN session.
- **RDS is changed from the screen**, on its own page: the data, the name (PS) modes, the RadioText rotation, the sources on or off, the timetable and the saved set in use, sent whole to SYNWAVE-SERVER after a question. A change made elsewhere meanwhile is refused.
- **The output level and its timetable are set from the screen** (button of the PA / Power page). A level above the licensed limit is refused by the server and the screen says the limit; by hand it only goes with the RF off.
- **The multiplex editor follows the server**: channel mode where the station service offers it (nothing is sent unless one is chosen), where ETI and EDI go, the state of the input of each station, the functions the server can turn off (shown, and switched from the screen with the permission to configure) and the refusal of a function that is off.
- **Every kind of change can be switched off** in Settings: equipment settings, RDS, output level, level timetable and DAB+ multiplex.
- Editors that need the permission to configure are no longer offered to PIN sessions, which the server refuses.
- The parity check with Studio is run locally before each push instead of by a workflow that copied other repositories.

### Output level and its timetable

- **The PA page says the output level the server holds**: the level in force and the one set, the ceiling, where a gradual change is going, why (timetable, date, by hand, default or held because the clock is not trusted) and whether the level timetable is on, in the eight languages. Read only: the timetable and the ceiling stay in SYNWAVE-STUDIO. Needs a SYNWAVE-SERVER with `/api/power/timetable`; an older one shows nothing. Fonts generated again. Host tests and simulator pictures only.

### What the RDS editor of the server has on air

- **The alarms page says, with the programme and RDS notices**, the RDS preset on air and why, the texts taken from the timetable or from a data source, what of the RDS settings the server does not do and a server clock that is not synchronised, in the eight languages. Read only: the editor and the data sources stay in SYNWAVE-STUDIO, and the parity list says so. Fonts generated again. Host tests and simulator pictures only.
- The parity check reads types that extend a generic one again (`RdsSettings` was silently skipped).

### Disk used by the history

- **The equipment settings say what the history takes on the disk**, under the days of history kept: the space used, the space a day and the days the disk has room for, in the eight languages, as SYNWAVE-STUDIO does. Read only, shown only when the server reports it. Fonts generated again, no new glyph. The catalog of settings follows SYNWAVE-CORE: from the factory the history is kept 24 hours. Host tests and simulator pictures only.

### A clearer screen at a glance

- **The transmitter states are said in the eight languages.** The page shows where the unit is in large letters, coloured by what it means, and the state of the transmitter, the RF condition, the permission and the last order in words with the code of the server beside them; alarm severities, station sources and audio input states are translated too. A code the screen does not know is shown as it came.
- **Readings as large tiles** on the PA / Power page, the FM frequency in large figures with the peak deviation on a bar marked at the 75 kHz limit, level meters on the FM audio input and on each DAB service, and filled spectra and a thicker history line.
- **Keyboard, text boxes and lists in the colours of the theme** instead of the white ones of the library.
- **The receiver of the analyzer is tuned from the screen**, as in Studio: steps of the frequency, the DAB blocks on the DAB page, the width seen and the gain. Nothing is sent until it is confirmed, it needs the permission to configure, and it changes reception only. Needs a SYNWAVE-SERVER that takes `/api/analyzer/tuning`.
- `tools/make_fonts.py` stops with the reason when `@fontsource` is not 5.2. Fonts generated again. Host tests and simulator pictures only.

### Multiplex editor and level meters on the screen

- The streaming tab makes and changes the multiplex: add, edit, reorder and remove stations (name, address, backup, labels, text, service identifier, programme type, language, DAB+ or DAB, bit rate, protection), rename the ensemble, save, load, copy, delete or empty whole multiplexes, and stop or start the output, with an on-screen keyboard, a confirmation that says what is interrupted and the technician code or a person signed in. A sign in without the permission to configure (also a PIN session) only watches.
- Broadcast level meters for each station: green, amber and red zones, RMS, held peak and full scale lamp, asked five times each second.

- **The waterfall of the analyzer no longer disappears without a word.** The screen asks the server for it already cut to the 60 rows and 256 columns it draws (needs a SYNWAVE-SERVER that takes `rows` and `cols`); if an answer is still too large for the screen, the card says so in the eight languages and it is not downloaded again for a minute.
- **The state of the unit is named.** The transmitter page shows it in the eight languages with the code of the server beside it (`TX_ACTIVE`, `ARMED_MUTED`...), from the catalog of SYNWAVE-CORE; a code the catalog does not have is shown as it is. Fonts generated again, with `@fontsource` 5.2 (`tools/make_fonts.py` says so: 5.3.2 does not convert). Host tests and simulator pictures only.
- **The state of the DAB multiplexer is named and translated.** The streaming stations tab showed "Equipment state: running" with the state in English; it now names the multiplexer and says starting, running, with faults or stopped in the eight languages. A state the screen does not know is shown as the server writes it. The fonts already had every glyph (generated again, no change). Host tests and simulator pictures only.
- README (eight languages): the number of automated tests is the one the CI of main runs.

### Fixed

- The length check of a "main:sub" transmitter identifier no longer subtracts unsigned sizes.

## [0.0.5] - New screen design, DAB+ streaming stations and analyzer waterfall

- **DAB+ streaming stations on the screen, only shown.** A third tab of the Stations page lists them with the source each one uses, the title of the stream, level meters and their alarms, with the multiplex they belong to; the alarms page notes what is wrong with them. They are added, changed and listened to in SYNWAVE-STUDIO.
- **Live waterfall on the analyzer tabs**, under the spectrum, newest on top, marked when the data is simulated. Fonts generated again. Host tests and simulator pictures only; nothing has run on a display or against a server.
- The parity list with Studio says that the DAB+ streaming stations of Studio are not on the screen yet.
- **A tidier screen, in step with SYNWAVE-STUDIO.** The menu groups the pages by area, each with its icon; the bar on top shows the state of the equipment and the link on every page, with stop and RF mute apart (stop only where the screen may ask for it, both after the same question as before, and also in reach while the code keypad is open); the status page shows the power amplifier, the supply, FM and DAB with ETI and EDI as cards of readings, with a dash for what is missing and simulated data marked. No order or permission changed. Host tests and simulator pictures only.
- A person signed in with a PIN still changes the settings of the equipment now that the server gives a screen session no `configure` permission (`equipment_settings` of `GET /api/v1/me`).
- README (eight languages): what a person signed in can do from the screen, the history, RF analyzer and notices pages, and their pictures drawn by the screen simulator.
- **Arm and transmit from the screen.** For a person signed in with a PIN that the server allows (`SYNWAVE_PANEL_ARM=1`, off from the factory): antenna or dummy load after a question, then the summary of the server and a button held for two seconds. Stopping is unchanged.
- The parity list with Studio says that applying a DAB multiplex to the chain is left to Studio.
- **History charts** of the six main quantities (1 hour, 24 hours, 7 days), **analyzer tabs** on the FM and DAB pages and **programme and RDS notices** on the alarms page, all only shown; without data they say so.
- **Acknowledge alarms and clear latched faults** from the alarms page, for a person signed in whose role allows it.
- **Idle lock.** The session ends after the time the server sets (5 minutes, 1 to 30) without a touch, and the Status page is shown.
- **No technician code for the equipment with PIN sign in on.** Settings, station sources and the renewal of the time without a reference need a person signed in; the code stays for the screen itself.
- **One-time code** when a person with two-step sign in sets their PIN.
- **The setup assistant opens by itself once** on equipment never set up, as the server or the compute module says.
- Fonts generated again. Host tests and simulator pictures only; nothing has run on a display or against equipment.

- Parity with SYNWAVE-STUDIO: the ceiling of the output level is listed as left out of the screen, with the reason.
- **Stations and audio inputs on the screen.** A new page lists the stations with the source each one uses, to choose after a question (the server decides who may), and the audio inputs with their state, a page at a time.
- **Lists over the USB link.** `VIEW`, `PAGE_REQ` and `PAGE` in the display and in `synwave-hmi-link`: stations, audio inputs and alarms, only shown; a list without an answer is said to be not available, never empty.
- **Sign in with a PIN.** The server checks it and limits the session; only over HTTPS, kept in memory, signed out after five minutes without a touch. Setting one's own PIN takes the password. Needs a SYNWAVE-SERVER with `SYNWAVE_PANEL_PIN=1`.
- **Setup assistant** on the System page: language, network, server, technician code and a check, taken up where it was left. It writes nothing to the equipment and arms nothing.
- The request to mute is on the bar of every page. Fonts generated again. Host tests and simulator pictures only; nothing has run on a display or against a server.

- **Renew the time without a reference.** While the time reference is lost, the transmitter page has a button that, after a question, asks the server for a new period, for FM only; it says when DAB has to wait for the reference. It needs a token that may arm, and arms and transmits nothing. Fonts generated again. Host tests and simulator pictures only.

## [0.0.4] - Live readings, settings and stop from the screen

- **Stop from the screen.** The transmitter page shows where the equipment is and the last order to arm or activate, and has a button that asks the server to stop and disarm after a question. The screen still does not arm or activate. Host tests and simulator pictures only.
- The list of parity with Studio says why the screen does not arm or activate the transmitter.
- **Front LEDs limited to 400 mA.** `led.max_current_ma` is now 400 from the factory and 400 is also the most it takes; a larger value is refused and the factory value stays.
- Catalog of the screen brought up to SYNWAVE-CORE quantities 1.2: heatsink base temperature, fan running hours, loads switched off to save power and the stored output level ceiling, in eight languages, with their glyphs in the fonts.
- The list of parity with Studio says why the screen has neither the RF analyzer panel nor the notice channels of Studio.
- **Parity with Studio checked in CI.** A new workflow reads the current SYNWAVE-STUDIO and SYNWAVE-CORE and fails when Studio has an area, a route or a reading that the screen neither shows nor leaves out with a written reason (`tools/studio_parity.json`), or when the catalog embedded in the screen is behind SYNWAVE-CORE.
- The screen now shows what Studio showed and it did not: the time left without a reference and the local only lock (transmitter page), the RDS clock time, the short labels, programme type, language and start of each sub-channel of DAB, and which setting the server refused. Host tests and simulator pictures only.
- The simulator of the screens fails when a text does not fit in its box in any of the eight languages.
- README (eight languages): the screen pictures are drawn again by the simulator with made-up data, with the FM, DAB, amplifier and equipment settings pages in place of the former audio and RDS pages.
- **Settings of the equipment on the screen.** The settings of the catalog by group and channel, and the alarm limits of every quantity, in eight languages: read from the server and changed with the technician code and a confirmation. Changes that need the RF off are not offered while it is not, nor what the token may not write; the server refuses with its reason, which is shown, and the last change can be undone. No setting turns RF on. Host tests and simulator pictures only; nothing has run on a display or against a server.
- **FM and DAB pages.** FM, with its signal (and the multiplex spectrum), audio input and RDS, and DAB, with the multiplex, its services and the ETI, EDI and TIST outputs, per channel, from the snapshots of the server, read while the page is open. They take the place of the audio and RDS pages, which showed settings by draft names. A channel that is not from hardware is marked as simulated and what it does not say is shown as a dash. Host tests and simulator pictures only.
- **Amplifier and power page.** Four parts with every reading of the server: power amplifier, power supplies and consumption, temperatures and fans, and frequency and reference, each with its name in eight languages and its instance. The readings have left the transmitter page. Host tests and simulator pictures only.
- **Live readings on the first page.** Forward and reflected power, VSWR, amplifier temperature, total consumption and carrier frequency, with their names in eight languages. A reading that is not from hardware is marked as simulated, one that is old or faulty says so, and without a value a dash is shown, never 0. The other pages show every reading of the server by name and instance. Host tests and simulator pictures only; nothing has run on a display or against a server.
- **Pairing with the server.** Over HTTPS, the default, the screen connects only to the certificate whose SHA-256 fingerprint a person confirmed: it reads it, shows it and keeps it after the confirmation. An address typed without a scheme is taken as HTTPS, and another certificate or another address forgets the token. A server behind a certificate of its own can now be used; a saved HTTPS server has to be paired once.
- Plain HTTP, still off by default, only reaches addresses of the local network.
- Every password, token and technician code field has a button that shows what is typed.
- Host tests and simulator pictures only; nothing has run on a display or against a server.

- README (eight languages): the quick facts give the number of automated tests. The list of repositories includes SYNWAVE-IOS.

### Changed

- The project manifest and the texts of the README files (eight languages) describe what the repository does today in place of calling it a skeleton.
- README (eight languages) brought up to date from the shared sources: what is here today and the features row of the status table now say what is in the repository.
- The picture of the former About page is removed: that page is now part of the System page.

### Added

- The transmitter page says in words the transmit conditions not met, `SIGNAL_READY` among them, in eight languages; a code it does not know is shown as it came.
- A token of the role `auditor` is told apart: the screen does not ask for the state, which is closed to it, and the server pages say that another token is needed. The audit is not shown on the screen. Host-tested parsing; nothing has run on a display.

## [0.0.3] - Station pages on the screen and a technician code for updates

### Changed

- The screen has ten pages in its side menu; the server settings are now the second part of the Network page and the About page is part of the new System page. The network server, when set up, is also read for these pages while the USB link is the data source; the state shown and the mute still come from the chosen source.
- Switching plain HTTP on needs the technician code and then the confirmation.
- Installing an update from the screen needs a technician code and then the confirmation, and is not offered while the equipment transmits.

### Added

- Pages for the transmitter (state, RF condition, blockers, the three mute readings and the telemetry), the audio input, the DAB multiplex, RDS, alarms (active and past) and the system, in eight languages. They only show what the network server reports and say what it does not; audio, DAB and RDS are read from the configuration in force by the setting names of SYNWAVE-ENCODER and SYNWAVE-MUX (draft, the server does not define them). Host-tested parsing (`tests/test_detail.cpp`) and simulator pictures only; nothing has run on a display.
- Restarting the screen and resetting its settings from the System page, each behind the technician code and a confirmation; the code itself is kept. A restart is not offered while a new version is still on trial.
- Simulator pictures of the new pages in `docs/screenshots`.
- Technician code set on the screen (4 to 12 digits, none from the factory, only its salted hash kept), changed only with the current one; after `SYNWAVE_CODE_TRIES` wrong ones (default 5) the screen waits `SYNWAVE_CODE_LOCK_MINUTES` (default 15), also over a restart. A forgotten code needs the flash erased.
- Documentation of the tests and of the security design of the screen (`docs/TESTING.md`, `docs/SECURITY_DESIGN.md`).
- Pictures of the screens in the README files (`docs/screenshots`), drawn by the screen simulator with made-up data; they are not photographs of a panel.
- Screen of the display (LVGL 9, JD9165 panel and GT911 touch): status with the request to mute behind a question, network, server, settings, update and about pages (`main/`, `docs/PANEL.md`). No order on it arms or transmits. Compiled in CI and drawn by a simulator only; nothing has run on a display.
- Five colour themes, the main one in white, silver, red and black, and the texts in eight languages with their fonts (`core/themes.hpp`, `core/screen_text.hpp`, `tools/make_fonts.py`).
- Wi-Fi through the ESP32-C6 (search, join, forget) and the cable network with DHCP.
- The server over the network as a second data source (the USB link stays the default): the state and the request to mute of SYNWAVE-SERVER, silent only when confirmed; plain HTTP is refused unless switched on.
- Program updates from the newest GitHub release or from a package sent to the screen, both off by default, with Ed25519 signature, version and project checks and rollback; `tools/sign_firmware.mjs` and `tools/send_package.py`.
- Screen simulator (`tests/screens/`) with its workflow, a workflow that keeps the firmware images of a pull request, and host tests of the settings, texts, server answers and update checks.
- Draft of the USB link between the display and the compute module (`docs/USB_PROTOCOL.md`): framed messages with CRC-32C and COBS, the display end (`core/panel_link.hpp`) and the service `synwave-hmi-link` (`core/link/`), which takes the state from the server of the same computer and answers a mute. Tested on a PC with a simulated port only; nothing has run on real hardware.
- The firmware opens the native USB port, keeps the link with the compute module and follows the received state (`core/panel_app.hpp`, `main/app_main.cpp`); there is no screen or LED strip driver yet, so changes are written to the console on UART0. It never waits to write. The loop is tested on a PC; the firmware is compiled in CI only.
- Proposed interface between `synwave-hmi-link` and the supervisor (`docs/SUPERVISOR_INTERFACE.md`): one mute order over a local socket (`supervisor.socket`, `supervisor.timeout_ms`), with a simulated supervisor for the tests. An order without an answer stays unconfirmed. No supervisor serves it yet, and without the socket a mute is answered as failed.
- The front-panel LEDs follow the received state, and no healthy state is shown without a link, with data older than 3 s or with an RF reading that is missing or contradicts the state.

### Changed

- README (eight languages) and architecture page brought up to date from the shared sources: the screen of the display and the USB link with the compute module.

## [0.0.2] - First release

### Added

- Manual package build (`package-build.yml`, started by hand): the ESP32-P4 images (application and complete), with `SHA256SUMS` and a build-provenance attestation. The files are not signed and no release is published by it.
- Front-panel LED control, host-tested with a simulator only (nothing has run on real hardware): a model that turns the equipment state (transmitting, RF mute, alarm, standby, unknown) into a colour and a pattern in the SYNWAVE colours, an estimate of the strip current, a limiter that always keeps the estimate under the configured limit, an abstract strip driver with a host simulator, and a controller that sends only changed frames.
- LED settings read from the configuration file (`led.enabled`, `led.count`, `led.brightness`, `led.max_current_ma`, `led.data_gpio`) with conservative defaults (brightness 64, 500 mA, 56 LEDs, GPIO4) and hard ceilings; a sample file and the wiring notes are in `docs/`.
- Regression tests of the effects, the limits, the configuration parser and the controller.
- Coverage-gap tests of the LED model, each registered in `ctest` by name: strips with 0, 1 and 2 LEDs (including the chase), a current limit of 0 mA and a limit equal to the idle current, the budget check with the strip disabled, the limit flag and estimate after an unchanged frame or a failed send, times next to the 32-bit wrap, and duplicate, empty and malformed keys in the configuration text.

### Fixed

- `led.data_gpio=24` and `25` are now refused (the default, GPIO4, stays): they are the native USB port of the display, its only link with the compute module. The wiring notes now say that the strips have a 5 V output of their own on the carrier board, separate from the USB of the display, and that the FAULT and RF LEDs are wired to the safety circuit and not driven by this software. Host-tested only; nothing has been verified on real hardware.

- LED effects no longer jump in phase when the 32-bit millisecond tick wraps (every 49.7 days): the controller extends the tick to a 64-bit time and `render_frame` takes a 64-bit time. Host-tested only (`clock_wrap_keeps_phase`); nothing has been verified on real hardware.

- `led.max_current_ma=0` is now rejected by the configuration parser with a clear reason (`first_error`) and the default of 500 mA stays: a 0 mA limit could never be met, so every LED would be off and the strip always over budget. The budget check with the strip disabled is unchanged (it is still computed). Host-tested only (`config_rejects_zero_current`); nothing has been verified on real hardware.

### Changed

- The firmware build is now fixed for the display of the equipment: ESP32-P4 revision 3.0 or later (the measured unit is 3.2; a build for older revisions is refused at compile time), 16 MB flash with two application partitions and rollback, partition table at `0x10000`, PSRAM at 200 MHz with execute-from-PSRAM, and the console on UART0 so that nothing else is written to the native USB port. A host test checks these files and that the sources never sleep or take over the USB pins. Compiled in CI only; nothing has been verified on real hardware.
- The project manifest now declares `evidence: simulator`: the front-panel LED model, the current limiter, the configuration parser and the controller are tested on the host against a strip simulator with injectable send failures (`tests/test_led.cpp`, run by `ctest` in CI). The front panel has not been validated on real hardware: the project stays hardware bound and maturity stays scaffolding.

- The name and e-mail of the author are now in the file headers and in an author section of the README in the eight languages.
- README (eight languages): SYNWAVE-UPDATER added to the related repositories.
- The workflows use the newer pinned versions of the actions they call.

## [0.0.1]

- Repository skeleton: Host-tested freshness rule and a minimal ESP-IDF application for ESP32-P4 that only starts and logs.
