# Testing SYNWAVE-HMI

```bash
cmake -S tests -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The logic of `core/` is compiled for the computer: `test_panel_core`, `test_freshness`, `test_link`, `test_supervisor_socket` (Linux), `test_led`, `test_build_settings`, `test_tech_code`, `test_detail` (what the pages read from the server). `tests/screens` draws the pages with LVGL to images in the eight languages and fails when a letter has no glyph or a text does not fit in its box. `tests/test_studio_parity.py` (Python, `python -m unittest discover -s tests`) tests the parity guard with Studio. CI also builds the firmware.

Not covered: the display, the touch controller, Wi-Fi, the cable network, the USB link and an update on a real board. The screen has not been tried on hardware.
