# tdisplay_hub

Central touch dashboard (hub) on a LilyGO T-Display V1.1 with an external 2.8" touch display, portrait.
OctoPrint first. AdGuard, OpenWrt and others come later.

## Read before UI work

Always read these before writing or changing any UI code:
1. `docs/UI.md`: instructions, screen list, what every button does, rules.
2. `docs/ui_reference.html`: the UI itself. Read as text for exact styles, or open in a browser to click through it.
3. `docs/screens/*.png`: picture of each screen. Look at the one you are building.
4. `docs/ui_layout.json`: positions, sizes and colors in real pixels.

Match the design. Ask me before changing it.

## How to answer me

- Short, direct, caveman style. No filler.
- Give code only when I ask for it. Otherwise steps.

## Always update this file

After any work, update this file before finishing: status, next steps, pins, decisions, open questions.
Only write "works" if it was seen on the real board. Otherwise say "compiles only" or "not tested".

## Status (31 Dec 2026)

Done:
- Wiring works: backlight and drawing seen on the real board.
- UI design done for the hub and OctoPrint. See `docs/UI.md`.
- 2.8" panel axis and color fix confirmed on the real board: red is red, text upright, no noise strip, border on 4 edges.
- Touch works on the real board: `touch_test` passed. Cause of the earlier failure: T_CLK (25) and T_CS (22) wires were swapped.
- Hub UI with fake data: all screens and buttons, plus the built-in screen view. Works on the real board, user says it is perfect. Also tested on the PC (`test/host/run.sh`).

Not confirmed on hardware yet:
- Built-in screen output. Not mentioned by the user yet, ask.

Not started:
- Link to the Pi, real data, touch commands back to OctoPrint.

## Next steps

1. Decide the link to the Pi: Wi-Fi or USB serial (open, see below).
2. Write the real link: a class like `FakeOcto` that implements `OctoLink` and fills `OctoStatus`.
3. Extend the Pi bridge: ack for commands, file pages, thumbnails 114, 72 and 40.
4. Real clock from the Pi.

## Code

| File | Job |
|---|---|
| `src/main.cpp` | Hub firmware: setup, touch, buttons, sends changed strips to both screens |
| `src/hub.*` | Home screen, navigation, tap handling |
| `src/octoprint.*` | OctoPrint: data (`OctoStatus`), tile, screens, buttons. Does not know the link |
| `src/fake_octo.*` | Fake printer and clock. Print time runs 60x |
| `src/canvas.*`, `src/ui.h` | Drawing into a 240x40 strip, colors, time format. Plain C++, no Arduino |
| `src/assets.*` | Fonts, icons, demo thumbnails. Made by `tools/gen_assets.py`, never edit by hand |
| `test/host/` | PC test. `test/host/run.sh <folder>` also writes a picture of every screen |

Demo: button 35 = host lost on / off, button 0 = turn picture 180.

Decisions:
- After a tap the button looks pressed until the printer answers with the command id (`ack`), or 5 s pass. Home always works.
- No data for 10 s = NO HOST.
- 400 ms tap guard after every screen change, so a double tap on Cancel can't hit Stop now.
- Files page buttons wrap around.
- Dismiss and Back only hide the job on the display (READY). The printer state is not changed.
- Tile gray is 101010, because 141414 looks greenish in 16-bit color.
- Added to the design, accepted with the UI on 31 Dec 2026: pressed look, `Stopped at 2:57` in red for a cancelled last job, built-in screen when not printing.

## Hardware

- Board: LilyGO T-Display V1.1. ESP32, assumed no PSRAM, 4 MB flash unless checked.
- Display: 2.8" 240x320 SPI module with touch. Assumed ILI9341 + XPT2046, chip marking not checked.
- J1 on the display is open, so VCC = 5V. If J1 is ever soldered closed: VCC = 3V, never 5V.
- Mounted in a 3D printed case, held in portrait.

| Display | GPIO |
|---|---|
| CS | 33 |
| RESET | 32 |
| DC | 27 |
| SDI (MOSI) + T_DIN | 26 |
| SCK + T_CLK | 25 |
| T_CS | 22 |
| T_DO | 39 |
| T_IRQ | 38 |
| LED | 3V |
| SDO (MISO) | not connected |

Built-in 1.14" ST7789, 135x240: MOSI 19, SCK 18, CS 5, DC 16, RST 23, backlight 4.
Buttons, active low: 0 and 35. Battery ADC: 34, enable 14.

Pin rules:
- 2.8" display and touch share HSPI. Built-in screen uses VSPI.
- 36 to 39 are input only, no internal pull-up.
- Avoid 12 (boot fails if high). 2 and 15 are boot pins too.
- Keep SDO disconnected. It can fight touch data on the shared bus.

## Panel quirk

With the normal LovyanGFX `Panel_ILI9341`, the picture was sideways and mirrored, with an undrawn noise strip,
and red and blue were swapped. White and black were correct.

Fix in `include/displays.h` (confirmed on the board):
- `Panel_Hub28` overrides `getMadCtl()` and toggles `MAD_MV`.
- `rgb_order = true`, `invert = false`.
- `setRotation(2)` should be upright as the case is held. Button 0 toggles 2 / 0 and saves it.

NVS namespace `touch`: `rot` (rotation), `cal` (8 x uint16 touch calibration).

## Repo

https://github.com/RITO20/tdisplay_hub (private), branch `main`. Never commit Wi-Fi passwords or API keys.

## Build

- PlatformIO: `espressif32@6.9.0`, board `lilygo-t-display`, Arduino core 2.0.17.
- LovyanGFX 1.2.0 from the GitHub tag zip. `lovyan03/LovyanGFX@1.2.0` is not found in the PlatformIO registry.
- Envs: `tdisplay` (hub, default), `touch_test`, `wiring_test` (old `main.cpp`, has its own copy of the display setup).
- Touch test: raw check, 4 targets, 5 check taps, draw pad. Saves `cal` only on PASS. Button 35 restarts, button 0 flips.
- Upload port is fixed to the T-Display's USB serial number in `platformio.ini`. A ZMK keyboard is also a serial port on this PC. New board = change it there. PlatformIO wildcards do not match `/dev/serial/by-id`.
- `pio run -t upload`, `pio device monitor` (115200). Upload fails: hold button 0 while it starts.
- 2.8" SPI write clock is 20 MHz. Try 40 MHz once stable.
- In LovyanGFX, `uint32_t` colors are RGB888 and `int` / `uint16_t` colors are RGB565. Write `0x00E0FFu`.

## Reference project

https://github.com/RITO20/nrf_octoprint_dashboard

My earlier dashboard: XIAO nRF52840, 1.8" ST7735, USB serial. Reuse from it:
- `tools/octoprint_bridge.py`: Pi side. OctoPrint REST, thumbnails, fake mode.
- `src/serial_link.cpp`: line protocol. `S|key=value|...` for status, `T|slot|id|w|h` + raw RGB565 for thumbnails.
  Screens: idle, loaded, print, pause, done, cancel.
- It only sends status from Pi to display. Touch needs commands from display to Pi.

## UI spec

Short version. Full instructions are in `docs/UI.md`.
`docs/ui_reference.html` and the PNG files are drawn at 2x. Divide their pixel values by 2. `docs/ui_layout.json` is already real pixels. JSON and PNG files were made again from the HTML on 31 Dec 2026.

Real pixels, 240x320:
- Header 32 high, state color background, black text. Home button 44x32 at the left, clock at the right.
- Body padding 8. Print thumbnail box 116x116, picture 114x114.
- Bottom button row 56 high, buttons 42 high, gap 6, radius 4.
- Big numbers in bold mono (Noto Sans Mono), labels in Noto Sans bold.

| Use | Color |
|---|---|
| Background | 000000 |
| Printing, loaded, main action | 00E0FF |
| Complete | 00FF66 |
| Paused | FFA500 |
| Error, cancelled | FF4040 |
| Cancel button text | FF6B6B |
| Labels | A6A6A6 |
| File name | D6D6D6 |
| Tile and button background | 141414 (firmware uses 101010) |
| Button border | 5A5A5A |
| Divider | 333333 |

Screens:

| Screen | Buttons |
|---|---|
| Home hub | OctoPrint tile, AdGuard and OpenWrt slots marked "Later" |
| Ready | Files, Reprint |
| Files | rows, Back, previous, next |
| Loaded | Files, Start print |
| Printing | Pause, Cancel |
| Paused | Resume, Cancel |
| Cancel check | Go back, Stop now |
| Complete, Cancelled | Dismiss, Reprint |
| No host | Retry |

Rules:
- No bed or nozzle temperatures. The printer's own screen shows them.
- Home button on every OctoPrint screen. Leaving never stops the print.
- Cancel always asks first.
- Reprint opens Loaded. It never starts a print directly.
- The built-in 1.14" screen can show a small view: %, time left, ETA, bar.
- Boot screen is not designed yet.

## Architecture (proposed, not built)

- One module per dashboard: hub tile, screens, data, own timeout. One dead service must not break the others.
- The Pi bridge talks to every service. The display only draws. API keys and passwords stay on the Pi.
- Every message carries a service name.
- New service = one Pi plugin + one screen module.
- Print done or failed: jump to the OctoPrint screen from anywhere. Not designed yet.
- A full 240x320 16-bit frame is 150 KB, likely too big without PSRAM. So the UI draws 40 px strips and sends only changed ones.

## Open questions

1. Link to the Pi: Wi-Fi (suggested, display can sit anywhere) or USB serial (simpler, reuses the bridge).
2. Exact driver chip on the 2.8" module.
