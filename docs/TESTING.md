# Testing SYNWAVE-HMI

```bash
cmake -S tests -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The logic of `core/` is compiled for the computer: `test_panel_core`, `test_freshness`, `test_link`, `test_supervisor_socket` (Linux), `test_led`, `test_build_settings`, `test_tech_code`, `test_detail` (what the pages read from the server), `test_editing` (what the screen changes of RDS and of the level), `test_dab_network` (the network settings of the DAB multiplex and the external encoder of a station). `tests/screens` draws the pages with LVGL to images in the eight languages and fails when a letter has no glyph or a text does not fit in its box. `tests/test_studio_parity.py` (Python, `python -m unittest discover -s tests`) tests the parity guard with Studio. The guard itself is run on your computer before every push:

```bash
git clone --depth 1 https://github.com/JuanenRac/SYNWAVE-STUDIO ../SYNWAVE-STUDIO
git clone --depth 1 https://github.com/JuanenRac/SYNWAVE-CORE ../SYNWAVE-CORE
python tools/check_studio_parity.py ../SYNWAVE-STUDIO ../SYNWAVE-CORE
```

CI also builds the firmware.

Not covered: the display, the touch controller, Wi-Fi, the cable network, the USB link and an update on a real board. On hardware it has only been seen that the firmware written to a display over USB is shown by it and that the display responds.
