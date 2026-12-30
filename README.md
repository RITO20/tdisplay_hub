# tdisplay_hub

LilyGO T-Display V1.1 + 2.8" ILI9341 / XPT2046 touch module.
Stage 2: hub UI with fake data.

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

## Run

Hub UI (fake data):

    pio run -t upload
    pio device monitor

Button 0 turns the picture 180 degrees. Button 35 fakes "host lost".

Touch calibration, needed once per board:

    pio run -e touch_test -t upload

Old wiring test:

    pio run -e wiring_test -t upload

UI test on a PC, with pictures of every screen:

    test/host/run.sh shots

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
