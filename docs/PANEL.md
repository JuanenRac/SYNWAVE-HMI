# The screen of SYNWAVE-HMI

Firmware for the Guition JC1060P470C display (7 inch, 1024 x 600, ESP32-P4 revision 3, ESP32-C6 for Wi-Fi), new panel by default. It is compiled in CI and its screens are drawn by a simulator. On hardware, only this has been seen: the firmware written to a display over USB is shown by it and the display responds. **Nothing else has been checked on a display.**

## Pages

The request to mute is on the bar of every page, a large button with a crossed speaker that fills in once the RF is said to be silenced; it asks before sending anything. Beside it an icon shows the data source (USB or network) in the colour of the link: green, data arrives; amber, the other end is there and data is missing; red, nobody answers. Touching it opens the Network page, which says it in words.

While the screen starts it shows the name, a moving wave and a bar that advances only as each step of the start is done (touch, network, services, link, pages).

At start a splash draws the animated SYNWAVE logo in layers (flowing lines, radio arcs, glow, the pulse of the ring and a shine over the name) with a progress bar that advances only as each step of the start is done. It looks the same with every theme and stays at least 3 s.

By default the display needs nothing but the USB cable to the compute module: every page reads and writes over it ([USB_PROTOCOL.md](USB_PROTOCOL.md)). The server over the network is the other data source, chosen on the Network page.

On the left there are five large buttons: **Status**, **Signal**, **RF**, **Alarms** and **Maintenance**. Signal is the path of the signal as a diagram of blocks (audio input, RDS, stations, DAB multiplex, transmitter, amplifier, outputs), each a button to its page; RF holds the transmitter, the power amplifier and the history; Maintenance the equipment settings, network, system, update, settings, setup assistant and **About** (version, license, author, source, this screen and the equipment).

### What the mode leaves out

What belongs only to FM or only to DAB is left out in two steps. First the **factory profile** of the equipment (`GET /api/v1/equipment`: `features`, `setting_groups`, `purpose`, `dac_module` and `power_model`; over the USB link the same object as `equipment` in `STATE`): without it (a server without the route, or a link that does not send it) the equipment counts as complete. Then what is **switched on** now, as the server says it (`enabled` of each channel in `GET /api/v1/outputs`, read again when the configuration changes) or, over the USB link, `fm_on` and `dab_on` of `STATE`. When the mode is not known, or nothing is switched on, everything is offered. **Show all** (Signal page and Settings, kept) brings back what the mode leaves out; what the factory left out it only shows as not available. An alarm that names something left out keeps its button to the page.

- **Status**: with readings of the server, gauges (forward power, VSWR, amplifier temperature and FM peak deviation, or DAB capacity used without FM), the two FM audio meters, the forward power of the last two minutes as this screen saw it, the reflected power, total consumption and carrier, and a button for all the readings; each is marked when it is not valid and shown as a dash, never as 0, without a value. Without readings, the state of the equipment (unknown without fresh data) and why there are none. The bar on top of every page shows the state of the equipment and the link, with the request to mute and, where the screen may ask for it, the stop, each after a question. Without a person signed in, the only orders the screen sends to the equipment are this one, the stop and, where the server has no PIN sign in, the settings and the source of a station with the technician code and the renewal of the time without a reference.
- **Transmitter**: state, RF condition, what blocks transmission (the conditions not met in words, SIGNAL_READY among them), the state of the equipment as the server says it, the last order to arm or activate, a button to stop and disarm after a question, the local only lock, the time left without a reference once it is lost, the three mute readings and, where the server allows it, arming and transmitting (below).
- **PA / Power**: every reading of the amplifier, the power supplies and consumption, the temperatures and fans, and the frequency and reference, by instance.
- **FM**: by channel, the signal (frequency, on air, deviations, MPX power and the multiplex spectrum), the audio input (source, levels, silence) and the RDS on air.
- **DAB**: by channel, the multiplex (block, ensemble, capacity and errors), its services with their sub-channels, levels and programme text, and the ETI, EDI and TIST outputs. Under the outputs, the network settings the DAB chain service has in use (ZeroMQ encoder inputs, live changes, EDI destinations) and, with the permission to configure and a service that takes them, a way to change them (`multiplex.apply` with `network`; the multiplex in use stays), with what became of the order.
- **RDS**: the RDS settings of the server in five tabs (data, name (PS) modes, RadioText rotation, timetable and saved sets, data sources on or off), changed from the screen and sent after a question (below). The profile chosen at the top (basic, intermediate, advanced, complete or rds2; the preference `rds_profile` of the server) says how much is shown; **rds2** is complete and a sixth tab with the plan of the RDS2 carriers (on or off and a level for each of 66.5, 71.25 and 76 kHz), which the server keeps and sends to no encoder. A server that does not take the profile leaves the choice for the session.
- **Output level** (button of the PA / Power page): the level in force and set and the licensed limit; the level by hand (only with the RF off), a temporary level and the level timetable. A value above the licensed limit is refused by the server and the screen says the limit; it changes nothing else (below).
- **About**: the version, license and source, and the equipment: board, factory purpose, power model, data source, server, its version and health, running time. A line without a value shows a dash and why.
- **Stations**: the stations (the source each one uses, and automatic, primary, backup or emergency to choose, after a question) and the audio inputs with their state, eight rows a page. The choice needs the server to allow it; where the compute module does not pass the pages over USB the list is only shown. Its third tab, **DAB+ streaming**, shows the multiplex of streaming stations of the server (`GET /api/stations`): capacity, where ETI and EDI go when the server says it and, for each station, the source in use, the title, the state of its input, level meters and alarms. With permission it is also made and changed there: services (name, addresses, labels, identifier, programme type, language, DAB or DAB+, bit rate, protection and, where the station service offers it, channel mode), order, name of the multiplex, saved multiplexes, the output, and the functions the server keeps on or off. A station may take its audio from an **external encoder** of yours (ZeroMQ, TCP or UDP at an IPv4 address and port; off as shipped), where the station service takes one: it then has no level meters, and ZeroMQ switched off or a port already in use show as alarms. Where the station service offers it, the **loudness leveller** of the multiplex (`POST /api/stations/leveller`) and of each station is chosen, each station says what levels it now and a chosen leveller that is not installed shows as an alarm. **DAB network** sets the ZeroMQ encoder inputs, the live changes of the multiplex and further EDI destinations (all off as shipped; `POST /api/stations/network`). Everything goes after a question; it is software only, with no radio output.
- **Alarms**: the active alarms first, then the past ones, newest first (20 at most). Without the pages, the list the compute module sends over the USB link, eight rows a page. A person signed in whose role allows it acknowledges an alarm with one press and clears a latched fault after a question that names it.
- **History**: a touch on a reading of the Status page (or the button of the PA / Power page) draws one of the six main quantities over the last hour, day or week, from what the server recorded; a time without value is a gap. Without history it says so.
- **Analyzer** (tab of the FM and DAB pages): in parts. *Overview*: the figures, the spectrum, the waterfall of the latest spectra (newest on top) and, where the analyzer says where it listens, a tuner card (frequency, with the DAB blocks on the DAB page, width and gain). *Spectrum mask*: the measured curve drawn against its limit, the verdict and the worst margin. On DAB, also *Constellation* (with the MER), *Impulse response* (echoes within and beyond the guard interval) and *Transmitters (TII)*. *Limits*: the limits of the server that raise alarms (each with its switch and figure), the parts of the measurement the analyzer can leave out and, when its signal is synthetic, simulated faults. Levels are relative and not calibrated; simulated or old data is marked; without an analyzer, or without an answer from it, it says so. Every change is sent only when confirmed, needs the permission to configure and changes only what is received and judged, never the transmitter. **Settings** has a switch for these screens (on as shipped; off, nothing of the analyzer is read) and one for changing it from the screen.
- **Programme and RDS notices** (on the Alarms page): a forced programme, the next change, entries the clock skips, a running traffic announcement, RDS on air that differs from what is set and whether an encoder takes those settings. The programme timetable is edited in Studio; the RDS also on the RDS page.
- **Equipment**: the settings of the equipment by group and channel (FM, RDS, audio input, DAB, outputs, reference, system) and the alarm limits of every quantity: the same ones SYNWAVE-STUDIO writes, from the catalog of SYNWAVE-CORE. A change needs a person signed in (or, where the server has no PIN sign in, the technician code) and a confirmation; what only goes with the RF off is not offered otherwise, nor what the token may not write. The last change can be undone. The server checks and audits everything.
- **Network**: Wi-Fi search, join and forget (the cable socket of the display is off as shipped, `CONFIG_SYNWAVE_ETHERNET`, and its address is shown only by a firmware built with it); in its second part the data source (USB link, the default, or the server over the network) and, for the network server only, the server address, the access token and the pairing with the server. Every password and code field has a button that shows what is typed.
- **System**: the person signed in (below); version, board, running time and memory of the screen; health, version and configuration generation of the server; restart and reset of the settings; the setup assistant.
- **Setup assistant**: language, network, server and pairing, technician code, a look at what blocks transmission, done. It writes nothing to the equipment, arms nothing and is taken up where it was left. It opens from the System page, and by itself once when the server says the equipment was never set up (no user and no setting written); without that word it never opens by itself.
- **Update**: see below.
- **Settings**: eight languages, five themes (the main one is white, silver, red and black) and the brightness.

All pages work with either data source. Over the USB link the compute module has to offer them (`hmi-bridge`, as shipped; `SYNWAVE_HMI_API=0` switches it off); with an older program only the state, the mute and the lists of stations, audio inputs and alarms are there, and the other pages say so. Without a server, or without an answer of the last three seconds, they say so and show nothing old. A token of the role auditor may only read the audit, which the screen does not show: the state is not asked for and these pages say that another token is needed. While anything shown is simulated, one notice in the bottom right corner says so on every page; no card or reading repeats it.

## Audio processor

Opened from **Signal**. FM and DAB are two processors (the FM one of SYNWAVE-BROADCAST and the DAB+ loudness leveller of SYNWAVE-MUX) and the page says which one is being changed; there is one unit for each channel. Every unit is off as shipped. The page reads `GET /api/processor` and the meters of the unit shown (`GET /api/processor/meters`, twice a second), and writes `POST /api/processor/units/{unit}` and `POST /api/processor/presets`, over the USB link or the network. A change needs the permission to change the programme, a person signed in (or, where the server has no PIN sign in, the technician code) and a confirmation. Presets are deleted in SYNWAVE-STUDIO. Simulation only: the server does not send the settings to the processor yet.

## Listen and meters

Opened from Signal. One source at a time (a station or a unit of the audio processor) with the points the server offers: stream in, encoder input and output, processor input and output. Each point has its peak and RMS levels; input, output or both are chosen with three icon buttons, here and on the processor page. A warning mark says a point is not measured from real sound.

The speaker button of a point plays it on the loudspeaker of the display, one point at a time, with a volume that starts at 40 of 100 and is held below the most the codec gives. It stops on leaving the page. It needs the computer on the USB cable and listening switched on in the server (off as shipped, switched in Studio); over the network the page only shows levels. Sound: 16 kHz, one channel, 16 bit, about 44 kB/s on the cable. Not tried on a display.

## Changes from this screen

RDS, the output level, its timetable, the DAB+ multiplex, the network settings of the DAB chain, the RF analyzer (tuner, limits and parts) and the settings of the equipment each have a switch in **Settings** (kept in the screen; all on as shipped, turning one back on asks the technician code where one is set). A switch only allows offering the change: it also needs

- a person signed in, or, where the server has no PIN sign in, a technician code set on the screen;
- the permission of the server: to configure. Where it is missing the screen says so and offers nothing;
- a confirmation. The server checks and audits every order, and none of them switches RF on.

A PIN session of SYNWAVE-SERVER may change the settings of the equipment (the level by hand among them) but not yet the RDS, the level timetable, the multiplex or its network settings: with PIN sign in on, those are changed in Studio until the server allows it, and the screen says so. A change made elsewhere meanwhile is refused (`base_revision`), not written over. What the screen does not show of the RDS settings is sent back as it was; a data source is added and set up in Studio.

## Parity with Studio

`tools/check_studio_parity.py PATH_TO_SYNWAVE_STUDIO PATH_TO_SYNWAVE_CORE` compares the screen with the sources of Studio and the catalogs of SYNWAVE-CORE. It reads two other repositories, so it is not a workflow: run it on your computer, with fresh copies of both, **before every push**. Every area, route and field of an answer that Studio has must be on the screen or be listed with its reason in `tools/studio_parity.json`, and `core/catalog_data.hpp` must be the one `tools/make_catalog.py` writes today.

## Signing in with a PIN

Off unless the server has `SYNWAVE_PANEL_PIN=1` (SYNWAVE-SERVER), and only over the USB cable or over HTTPS to the paired certificate. A person types their user name and PIN (6 to 12 digits) on the System page; the **server** checks it and decides what the session may do. It never administers. The screen keeps the session only in memory and forgets the PIN as soon as it is sent. "Set my PIN" takes the password of the user once, and the one-time code of a person with two-step sign in.

**Idle lock.** After the time the server sets (`SYNWAVE_PANEL_SESSION_S`, 5 minutes, from 1 to 30) without a touch, the screen signs the person out and shows the Status page. While somebody is touching it, it tells the server so (`POST /api/auth/pin-touch`), and the server ends the session by itself otherwise. A change of server or data source signs out too.

With PIN sign in on, the technician code no longer changes anything on the equipment: settings, the source of a station and the renewal of the time without a reference need a person signed in. Until the server has said whether PINs are on, the screen behaves as if they were. Reading, muting and stopping always use the token of the screen.

## Arming and transmitting

Offered only when the server has both `SYNWAVE_PANEL_PIN=1` and `SYNWAVE_PANEL_ARM=1` (off from the factory) and the person signed in may arm and transmit. On the Transmitter page the person chooses antenna or dummy load and confirms; once the server shows the arming, still muted, the page shows where it would go, the active alarms and whether it is simulated, and a button to **hold for two seconds** to transmit. The server checks every condition, who asks and the digest of what was shown, and audits both orders. Stopping is unchanged and needs nobody signed in. The server arms only a simulated supervisor today.

## Protected actions

Installing an update, restarting the screen, resetting its settings and switching plain HTTP on need the technician code and then a confirmation; so do a change of a setting of the equipment and of the source of a station where the server has no PIN sign in. The request to mute needs only the confirmation, so that whoever is at the screen can silence the equipment. A reset returns the settings (language, theme, networks, server, token, updates) to their defaults and keeps the code.

## Server, over USB or over the network

Over USB the same routes are asked through the compute module, without address, token, certificate or pairing on the screen; the level meters follow `SUBSCRIBE` in place of the stream.

The screen reads `GET /api/v1/me`, `/system`, `/telemetry` and `/alarms` of SYNWAVE-SERVER once a second (`/telemetry/fm` or `/telemetry/dab` too while their page is open, `GET /api/info` only when the server has restarted or its configuration generation changed) and sends `POST /api/v1/rf/inhibit`; the Equipment page also reads `/api/v1/settings` and writes `POST /api/v1/settings` and `/settings/rollback`. The Stations page reads `/api/v1/programs` or `/streams` and writes `POST /api/v1/programs/{id}/source`; signing in uses `POST /api/auth/pin-login`, `/logout`, `/pin-touch`, and `/login` with `/pin` to set one; `GET /api/auth/panel` says every ten seconds whether PINs and arming are on, the idle time and whether the equipment was set up. The orders of a person are `POST /api/v1/transmitter/arm-request` and `/activate-request`, `/alarms/{id}/acknowledge` and `/maintenance/clear-fault`. While their page is open it also reads `/api/v1/history`, `/analyzer` (with `/spectrum`, `/fm` or `/dab` and, only after a new measurement, `/waterfall`; its tuner writes `POST /api/analyzer/tuning`; `GET /api/analyzer/alarms`, written with `POST /api/analyzer/alarms` and `/api/analyzer/options`), `/programme`, `/programme/preview` and `/rds`. The RF is shown as silenced only when the server says `CONFIRMED`.

Over the network only:

- Give it the token of a user that may read and mute (`operator`; `engineer` to change the technical settings), never an administrator.
- `https` is the default: an address typed without a scheme gets it. The screen connects only to the certificate it was paired with, and a different certificate is refused. SYNWAVE-SERVER speaks plain HTTP on its own computer, so HTTPS needs a TLS proxy in front of it.
- Plain `http` is refused unless it is switched on in the Server part of the Network page, and even then only to an address of the local network (private, loopback or link-local IPv4, `localhost` or a `.local` name), because the token travels in clear. The server itself listens outside its own computer only with `SYNWAVE_ALLOW_PLAINTEXT_REMOTE=1`; use that on a bench network only.
- Changing the server address forgets the saved token and the certificate.

### Pairing

1. In the Server part of the Network page, type the address (and the token) and press Save.
2. Press Pair. The screen reads the certificate of that address, without sending the token, and shows its SHA-256 fingerprint.
3. Compare it with the one of the server (in a browser, the details of the certificate; on the server, `openssl x509 -in <certificate> -noout -fingerprint -sha256`) and press "It matches: trust it".

Pair again when the certificate of the server is renewed. A certificate other than the one paired before makes the screen forget the token.

The settings, the Wi-Fi password and the token are kept in NVS, which is not encrypted.

## Settings on a microSD card

The last section of **Settings** saves the settings of the screen to the card (`/synwave-settings.json`) and imports them on the same or another screen. Both switches are off as shipped:

- **Use the card**: nothing touches the card while it is off. The card is mounted only for one export or import and released after it. FAT32 only (exFAT cards are not read).
- **Passwords in the file**: allowing them asks the technician code where one is set, and each export and import asks for a passphrase of 10 characters or more, which is not kept. The Wi-Fi password and the token of the server are then encrypted (PBKDF2-HMAC-SHA256 and ChaCha20-Poly1305). Off, the file holds neither.

The file holds the language, theme, brightness, name of the Wi-Fi network, address of the server, data source, update switches, which changes the screen offers and what it shows. It never holds the technician code, a PIN, a session or the accepted certificate. It is strict: a version, a kind of equipment and a SHA-256 over the settings (it finds damage, it is not a signature). A file that is broken, too large, of another version or of another equipment changes nothing.

Importing asks the technician code where one is set, then shows every change with its old and new value; only **Apply** writes them, and not if a setting changed meanwhile. A file can switch a protection on but never off: plain HTTP, the update ways, the changes offered and the emergency warning page stay off where the screen has them off. A file with another server address makes the screen forget its certificate, and its token unless the file brings one: pair again. A file with another network name forgets the Wi-Fi password unless the file brings one. The file is written to a temporary name, read back and then put in place, so that a card pulled out leaves the earlier one.

## Updates

Both ways are **off** until switched on, and nothing is installed without a person pressing Install. An image starts only when it is signed with the SYNWAVE update key (Ed25519 over `synwave-pkg/1|hmi|<version>|<sha256>`), is newer than the running one and is an image of this project. An update that does not stay up for one minute is rolled back at the next restart.

**Technician code.** Installing from the screen, from GitHub or from a received package, needs a code of 4 to 12 digits and then the confirmation; it is not offered while the equipment transmits. There is no code from the factory: it is set on the Update page (do it when the equipment is installed, since whoever is first at the screen chooses it) and changed only with the current one. Only its salted hash is kept, in NVS. After five wrong codes the screen waits fifteen minutes (`SYNWAVE_CODE_TRIES` and `SYNWAVE_CODE_LOCK_MINUTES`, chosen when the firmware is built), also over a restart. A forgotten code needs the flash erased. It stops a person at the screen, not one who can write the flash.

- **GitHub**: the newest release of this repository, with `synwave-hmi-<version>-esp32p4-app.bin`, `.sha256` and `.sig`.
- **A package sent directly**: "Receive a package" opens port 8480 for ten minutes and shows a code; send the signed image with `python tools/send_package.py <address> <code> <image>`. Three wrong codes close the door.

Signing, on the computer that holds the private key: `node tools/sign_firmware.mjs --key <key.pem> synwave-hmi-<version>-esp32p4-app.bin`.

## Writing it to a display

Take the artifact of the workflow `Firmware images` and write the complete image at address 0 (this erases what the display held):

```bash
python -m esptool --chip esp32p4 -p <port> -b 460800 write-flash 0x0 synwave-hmi-<version>-esp32p4-complete.bin
```

The console is on the UART port; the native USB port carries the link with the compute module.

## Fonts

`tools/make_fonts.py` writes `main/fonts/` from [Inter](https://github.com/rsms/inter) and Noto Sans JP and SC (SIL Open Font License 1.1). Run it after changing a text of `core/screen_text.hpp`.

## Paired phones

With the screen on the USB link to a computer running `hmi-bridge` with phones switched on, the settings page offers **Phones**: the switch of the Wi-Fi access (off from the factory), a QR that pairs one phone during two minutes, and the paired phones with their removal. The phone joins over the Wi-Fi network the screen is connected to (TCP port 7443) and then reaches the server through the screen with its own user and the rights of that user. The Wi-Fi is that of the ESP32-C6 of the display (`esp_hosted`), which has to carry a compatible firmware; Bluetooth is not done. Tried with host tests and the simulator only: not on a display, a radio or a phone.

## Clock

The time stands in the top right corner of every page. The screen has no clock source of its own: it reads `GET /api/v1/time` of the server every 30 s and counts on in between. The source is chosen: internet (NTP), or the time of the computer as it is, which works with no internet. A time of the computer that it has not synchronised is shown with a small warning sign. When the server gives no time, or has not answered for 150 s, a sign stands there instead: no time is made up.

Touching the corner opens the time zone (the region, then the place; the first choice is the zone of the computer), the source of the time and the time server (`POST /api/v1/time`). Where a technician code is set it is asked first; where the server asks for a person, only one signed in changes anything. The server keeps the settings. It does not set the clock of the computer.


## What the screen changes, beside SYNWAVE-STUDIO

The screen on its cable and Studio are clients of the same server. With signing in by PIN off (as shipped) the screen asks for no user nor PIN.

| What is programmed | Screen | Studio |
|---|---|---|
| FM frequency, level, deviation, stereo, pilot, pre-emphasis, limiter, sound sources and input levels | Yes (Settings of the equipment) | Yes |
| RDS data, names, messages, timetable, sources and the RDS2 plan | Yes | Yes |
| DAB blocks, levels, SFN, ETI and EDI outputs | Yes (Settings of the equipment) | Yes |
| DAB ensemble, stations, their order, network, switches, levelling and saved set-ups | Yes | Yes |
| DAB multiplex: apply | Yes | Yes |
| Emergency warning, audio processor, output level timetable | Yes | Yes |
| Tuner and analyzer limits, time and time zone | Yes | Yes |
| DAB multiplex: put back the previous one | No | Yes |
| Live orders to the DAB multiplexer (label, programme type, announcements, input, destination, reload) | No | Yes |
| The single weekly grid; forcing and releasing a programme by hand | No | Yes |
| RDS traffic announcement order, trying an RDS source | No | Yes |
| Deleting a processor preset | No | Yes |
| Station logos and emergency sound files (they need a file) | No | Yes |
| Accounts, roles, backups, nodes, recorder, phones, server settings | No | Yes |
