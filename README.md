# tdisplay_hub

LilyGO T-Display V1.1 + 2.8" ILI9341 / XPT2046 touch module.
Shows and controls OctoPrint over Wi-Fi.

## Wiring (J1 open)

| Display | T-Display |
|---|---|
| VCC | 5V |
| GND | G |
| CS | 33 |
| RESET | 32 |
| DC | 27 |
| SDI (MOSI) + T_DIN | 26 |
| SCK + T_CLK | 25 |
| LED | 3V |
| SDO (MISO) | not connected |
| T_CS | 22 |
| T_DO | 39 |
| T_IRQ | 38 |

J1 soldered closed: VCC goes to 3V, never 5V.

## Config

    cp config.example.ini config.ini

Fill in Wi-Fi name and password, the Pi's local IP and the OctoPrint application key. Then test it from the PC:

    python3 tools/check_octoprint.py

`config.ini` is ignored by git. Its values are built into the firmware, so build again after a change.

## Run

Hub:

    pio run -t upload
    pio device monitor

Button 0 turns the picture 180 degrees.

Demo with fake data, no Wi-Fi (button 35 fakes "host lost"):

    pio run -e demo -t upload

Touch calibration, needed once per board:

    pio run -e touch_test -t upload

Old wiring test:

    pio run -e wiring_test -t upload

Tests on a PC (after one `pio run`), with pictures of every screen:

    test/host/run.sh shots

## Open issues

- The display still loses the connection at random. Cause not known yet. The serial monitor prints a `[net]` line on every failure.
- The file list takes about 20 s after each start.
- Pause, Resume, Cancel and Start are not tested on a real print yet.
- New files show `--` for time and filament until OctoPrint has analyzed them.

## If wrong

| Problem | Fix |
|---|---|
| Big screen stays white | Check CS 33, RESET 32, DC 27, SCK 25, SDI 26 |
| Big screen dark | Check LED, VCC, GND |
| Noise or wrong pixels | Shorter wires, or lower `freq_write` in `include/displays.h` |
| Red and blue swapped | `rgb_order = true` in `ExtDisplay` |
| Colors inverted | `invert = true` in `ExtDisplay` |
| `raw --` while pressing | Check T_CS 22, T_DO 39, T_DIN 26, T_CLK 25 |
| IRQ always HIGH | Check T_IRQ 38. Touch still works without it |
| Upload fails | Hold button 0 while upload starts |
