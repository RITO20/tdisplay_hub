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

## Status (1 Jan 2027)

Done:
- Wiring works: backlight and drawing seen on the real board.
- UI design done for the hub and OctoPrint. See `docs/UI.md`.
- 2.8" panel axis and color fix confirmed on the real board: red is red, text upright, no noise strip, border on 4 edges.
- Touch works on the real board: `touch_test` passed. Cause of the earlier failure: T_CLK (25) and T_CS (22) wires were swapped.
- Hub UI with fake data: all screens and buttons, plus the built-in screen view. Works on the real board, user says it is perfect. Also tested on the PC (`test/host/run.sh`).

Not confirmed on hardware yet:
- Built-in screen output. Not mentioned by the user yet, ask.

OctoPrint checked from the PC (31 Dec 2026, `tools/check_octoprint.py`):
- OctoPrint 2.0.3. IP and key work for reading. Print commands with this key not tested.
- 288 print files, 218 with a thumbnail from `prusaslicerthumbnails`. First one checked: PNG 230x110, 5 KB, not square.

- API key belongs to an admin user. Should be replaced by a key of a limited user, because it is stored on the display.

Real Wi-Fi link: runs on the real board, the user saw the file list. Thumbnails were missing there. Fixed and flashed: the board log says every picture is `ok`. User confirmed: thumbnails and lazy loading work.
- Cause 1: the PNG decoder needs 44 KB in one piece, not available after the file list was loaded. Cause 2: the thumbnail plugin has no pictures for the newest 49 files (after 15 Nov 2026), why is not known. OrcaSlicer still puts them in the G-code.
- PC tests against a pretend OctoPrint pass. Read-only run against the real OctoPrint during a print worked: state, %, left, ETA.
- Not tested against the real OctoPrint: commands. File list, paging and pictures work in a read-only PC run.
- Loading the file list takes about 20 s, 30 to 47 s on the weak access point. Old memory numbers ("107 KB free, lowest 55 KB") were wrong: `ESP.getFreeHeap()` counts about 42 KB that normal code can not use. The log now shows the real value.

Connection drops, two causes fixed 31 Dec 2026 (measured on the board). Drops still happen, see Open issues:
- Two access points share the Wi-Fi name: one strong, one weak. The ESP32 joined the first one found. Now it scans all and takes the strongest.
- On the weak one the Pi never answered the ARP broadcast (`pi mac none`), while the router was reachable. Now the Pi's hardware address is saved (NVS namespace `net`) and asked directly.
- After the fix: 4 of 4 restarts connected in 7 s, then 6.5 minutes without one failure. Longer runs not tested.
- On every failure the serial log has a `[net]` line: signal, channel, router and Pi reachable, Pi address. Wi-Fi drops show their reason.

Disconnect hunt, 1 Jan 2027, measured on the board and the PC at the same time. Three separate faults:
- **Board restarted, out of memory.** Seen live: 2 KB for a download was not there, `new` aborted. Real free memory was about 30 KB, lowest 5.5 KB. Fixed: a round without memory is skipped. Board test with 152 bytes left: no restart.
- **Pi drops off the network.** 15 to 20 s without ping, from the wired PC too. Cause not known, needs the Pi's log.
- **Display locked out after a Pi dropout.** Wi-Fi, router and PC fine, only display <-> Pi dead, for minutes. Joined to the close access point (the router): Pi silent 7 of 7. Joined to the far access point: Pi OK 6 of 6, switching back and forth. Not fixed. Telling the Pi our hardware address again did not help.
- User wants the display to stay on the router, the other one is far away. So no access point switching in the firmware.
- Static IP for the display does not help. The Pi should get a static lease.

File list in flash, 1 Jan 2027: tested on the real board with a test copy that turns pages by itself (on the far access point): page change 40 to 80 ms, free memory about 43 KB instead of 30 KB, saved list usable right after a restart. User tried it: works great. The normal build (without the page turning) is flashed on the board since 1 Jan 2027.

## Open issues

1. **Display loses the Pi.** See above. User was updating the router on 1 Jan 2027. Router station list, 1 Jan 2027: Pi and display are both on the router's 2.4 GHz radio with a strong signal, PC is not. Suspect, not proven: the router does not pass traffic between two clients of the same radio. Seen again on 1 Jan 2027: display locked out while the PC got 39 of 40 pings. User is buying a Waveshare Ethernet / USB HUB HAT (B) for the Pi (Pi Zero size, 100 Mbit LAN) and wants this left alone until it arrives. Then: connect the Pi by cable, turn its Wi-Fi off, keep its IP (the LAN port has another hardware address, so the router lease must be changed), watch the display for a few hours.
   Free memory fell about 220 bytes per failed request during a lockout. Slow leak or not: not known, check it in a longer lockout.
2. A new file list still takes 20 s or more, but the saved one shows meanwhile.
3. Pause, Resume, Cancel, Start not tested on the real printer.
4. API key belongs to an admin user, swap it for a limited one (needs file download too).
5. Many new files show `--` for time and filament, OctoPrint has not analyzed them.
6. The thumbnail plugin stopped extracting pictures after 15 Nov 2026. Display works around it.
7. Built-in screen: a filament length of 100 m or more overlaps the word FILAMENT. Seen on PC pictures.

## Next steps

1. Disconnects (issue 1): waiting for the LAN HAT.
2. Test the print commands on a print that does not matter.
3. AdGuard and OpenWrt: design first.

## Code

| File | Job |
|---|---|
| `src/main.cpp` | Hub firmware: setup, touch, buttons, sends changed strips to both screens |
| `src/hub.*` | Home screen, navigation, tap handling |
| `src/octoprint.*` | OctoPrint: data (`OctoStatus`), tile, screens, buttons. Does not know the link |
| `src/octo_client.*` | Real OctoPrint link: commands, polling, file list, thumbnails. Plain C++ |
| `src/octo_tracker.*` | OctoPrint state text -> UI state. Notices complete and cancelled |
| `src/json_scan.*` | Reads JSON as a stream, for the 4 MB file list |
| `src/file_store.*` | File list and the pictures of the last 5 pages in flash |
| `src/thumb.*` | PNG -> RGB565 square, cuts empty edges. Finds the PNG inside G-code |
| `src/esp_env.*` | Wi-Fi, HTTP, NTP clock of the ESP32 |
| `tools/config_build.py` | Puts `config.ini` into a header in `.pio` at build time |
| `src/fake_octo.*` | Fake printer and clock, env `demo` only. Print time runs 60x |
| `src/canvas.*`, `src/ui.h` | Drawing into a 240x40 strip, colors, time format. Plain C++, no Arduino |
| `src/assets.*` | Fonts, icons, demo thumbnails. Made by `tools/gen_assets.py`, never edit by hand |
| `test/host/` | PC test. `test/host/run.sh <folder>` also writes a picture of every screen |

Button 0 = turn picture 180. Env `demo` only: button 35 = host lost on / off.

OctoPrint link, decisions:
- Two tasks on core 0: `control` (commands, `/api/job` every 2 s) and `media` (list, pictures). A tap never waits for a download.
- `/api/files` is 4.2 MB and costs the Pi about 5 s, so it is never loaded while printing. Loaded once after that, again when Files is opened and it is over 60 s old. Newest 300 files, SD card left out.
- The list is written straight to flash (LittleFS), never all in memory. Memory holds the page on the screen and 12 bytes per file. Pictures of the last 5 pages (20) stay in flash, the one not used for longest is replaced. A broken download keeps the old list.
- Start checks first that OctoPrint still has the file shown on the display. Commands older than 2.5 s are dropped.
- Pause and resume use explicit actions, never toggle.
- OctoPrint has no material: it is read from the file name (PLA, PETG, TPU, ABS, ASA, PC, PA), else `--`.
- Pictures: from the thumbnail plugin, else straight from the top of the G-code (`/downloads/files/local/`, stops reading once found, 64 KB at most). The key's user needs the file download permission.
- Big memory blocks (decoder, pictures) are taken once in `OctoClient::begin()`, called from `setup()` before Wi-Fi. Never in a constructor of a global object: too little memory there, the board restarts in a loop.
- Pictures load only for the screen or page shown. Until then the box says `Loading` (or `...` in the file rows). Cube icon = there is no picture.
- Files OctoPrint has not analyzed show `--` for time and filament. Many new files have that.
- Printer off but OctoPrint up: `NO PRINTER`. Retry then connects the printer. Never by itself.

Decisions:
- Clock times are 12 h with AM / PM (user request, 1 Jan 2027). Works on the real board, user said yes to the look. Design files were updated too. Durations stay `1:24`.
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

https://github.com/RITO20/tdisplay_hub (public), branch `main`. Never commit Wi-Fi passwords, API keys or network details (IPs, MACs, router models, channels). They live only in `config.ini` (git ignores it). `config.example.ini` is the empty copy.

## Build

- PlatformIO: `espressif32@6.9.0`, board `lilygo-t-display`, Arduino core 2.0.17.
- LovyanGFX 1.2.0 from the GitHub tag zip. `lovyan03/LovyanGFX@1.2.0` is not found in the PlatformIO registry.
- Envs: `tdisplay` (hub, default, needs `config.ini`, partition table `no_ota.csv`: 2 MB firmware, 1.9 MB storage, no update over Wi-Fi), `demo` (fake data), `touch_test`, `wiring_test` (old `main.cpp`, has its own copy of the display setup).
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
`docs/ui_reference.html` and the PNG files are drawn at 2x. Divide their pixel values by 2. `docs/ui_layout.json` is already real pixels. JSON and PNG files were made again from the HTML on 1 Jan 2027.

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
- OctoPrint: the display talks to it directly over Wi-Fi. The key is a separate application key of a limited user, because it is stored on the display. AdGuard and OpenWrt: decide later.
- Every message carries a service name.
- New service = one Pi plugin + one screen module.
- Print done or failed: jump to the OctoPrint screen from anywhere. Not designed yet.
- A full 240x320 16-bit frame is 150 KB, likely too big without PSRAM. So the UI draws 40 px strips and sends only changed ones.

## Open questions

1. Do the extension's thumbnails (PNG) decode and shrink fine on the ESP32 without PSRAM? Not tested.
2. Exact driver chip on the 2.8" module.
