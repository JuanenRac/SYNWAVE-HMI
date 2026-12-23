# The screen of SYNWAVE-HMI

Firmware for the Guition JC1060P470C display (7 inch, 1024 x 600, ESP32-P4 revision 3, ESP32-C6 for Wi-Fi), new panel by default. It is compiled in CI and its screens are drawn by a simulator. **It has not been tried on a display yet.**

## Pages

- **Status**: the state of the equipment (unknown without fresh data) and the request to mute, after a question. It is the only order the screen has: nothing on it arms or transmits.
- **Network**: Wi-Fi search, join and forget; the cable address (IP101, DHCP).
- **Server**: the data source (USB link, the default, or the server over the network), the server address and the access token.
- **Settings**: eight languages, five themes (the main one is white, silver, red and black) and the brightness.
- **Update**: see below.
- **About**: version and board.

## Server over the network

The screen reads `GET /api/v1/me`, `/system`, `/telemetry` and `/alarms` of SYNWAVE-SERVER once a second and sends `POST /api/v1/rf/inhibit`. The RF is shown as silenced only when the server says `CONFIRMED`.

- Give it the token of a user that may read and mute (`operator`), never an administrator.
- `https` uses the public certificate authorities: a server behind a certificate of your own is not accepted.
- Plain `http` is refused unless it is switched on in the Server page, because the token then travels in clear. The server itself listens outside its own computer only with `SYNWAVE_ALLOW_PLAINTEXT_REMOTE=1`; use that on a bench network only.
- Changing the server address forgets the saved token.

The settings, the Wi-Fi password and the token are kept in NVS, which is not encrypted.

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
