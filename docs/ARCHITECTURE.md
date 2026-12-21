# SYNWAVE-HMI architecture

The local console of the equipment, on an ESP32-P4 touch display.

It reaches the compute module over a dedicated USB link, without a network address. It is not a safety element: a stale value is shown as stale, never as zero or as good.

Flow: Touch display (ESP32-P4) -> SYNWAVE-HMI (host-tested core) -> Compute module (dedicated USB link).

## Today

A host-tested C++ core with the freshness rule and the front-panel LED control (state to colour and pattern, brightness and current limits read from the configuration file, an abstract strip driver with a simulator), and a minimal ESP-IDF application that only starts and logs. Only the simulator has run: no screen driver and no LED driver for the real strips yet.

![Architecture](../images/architecture.svg)
