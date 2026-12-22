# Changelog

All notable changes to this project are documented here.

## [Unreleased]

### Added

- Front-panel LED control, host-tested with a simulator only (nothing has run on real hardware): a model that turns the equipment state (transmitting, RF mute, alarm, standby, unknown) into a colour and a pattern in the SYNWAVE colours, an estimate of the strip current, a limiter that always keeps the estimate under the configured limit, an abstract strip driver with a host simulator, and a controller that sends only changed frames.
- LED settings read from the configuration file (`led.enabled`, `led.count`, `led.brightness`, `led.max_current_ma`, `led.data_gpio`) with conservative defaults (brightness 64, 500 mA, 56 LEDs, GPIO4) and hard ceilings; a sample file and the wiring notes are in `docs/`.
- Regression tests of the effects, the limits, the configuration parser and the controller.

### Changed

- The name and e-mail of the author are now in the file headers and in an author section of the README in the eight languages.
- README (eight languages): SYNWAVE-UPDATER added to the related repositories.
- The workflows use the newer pinned versions of the actions they call.

## [0.0.1]

- Repository skeleton: Host-tested freshness rule and a minimal ESP-IDF application for ESP32-P4 that only starts and logs.
