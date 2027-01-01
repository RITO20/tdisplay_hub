# UI instructions

How to build the hub UI in firmware. Target: 2.8" screen, 240x320, portrait, touch.

## Files

| File | Use |
|---|---|
| `ui_reference.html` | Open in a browser. Top one is clickable, all screens below. Drawn at 2x |
| `screens/*.png` | Picture of each screen, 480x640 (2x). `glance.png` is 270x480 |
| `ui_layout.json` | Position, size, font size and color of every item, already in real pixels |

If they disagree with each other, `ui_reference.html` wins.
`ui_layout.json` text boxes include empty space around the text. Use them for alignment, not exact glyph size.
All shown data is fake (file names, times, 67%).

## Screens

| Id | Header | Header color |
|---|---|---|
| `home` | none, big clock instead | |
| `idle` | READY | FFFFFF |
| `files` | FILES 1/3 (page / pages) | FFFFFF |
| `loaded` | LOADED | 00E0FF |
| `print` | PRINTING | 00E0FF |
| `pause` | PAUSED | FFA500 |
| `confirm` | CANCEL PRINT | FF4040 |
| `done` | COMPLETE | 00FF66 |
| `cancel` | CANCELLED | FF4040 |
| `nohost` | NO HOST | FF4040 |

`loaded`, `print`, `pause`, `done` and `cancel` share one layout: thumbnail, two big values, file name, bar, small values.
Write it once and pass the values in.

| Id | Big 1 | Big 2 (state color) | Small values |
|---|---|---|---|
| `loaded` | EST TIME | ENDS | FILAMENT, MATERIAL |
| `print` | DONE % | LEFT | ETA, ELAPSED, FILAMENT |
| `pause` | DONE % | PAUSED | LEFT, ELAPSED, FILAMENT |
| `done` | TOTAL | DONE AT | FILAMENT, MATERIAL |
| `cancel` | RAN FOR | STOPPED | REACHED %, MATERIAL |

`pause` and `cancel` dim the thumbnail to 45%. `pause` also draws two orange bars over it.

## Buttons

| Screen | Button | Goes to | Printer action |
|---|---|---|---|
| every OctoPrint screen | Home icon | `home` | none |
| `home` | OctoPrint tile | current OctoPrint screen | none |
| `idle` | Files | `files` | none |
| `idle` | Reprint | `loaded` with last job | select file |
| `files` | a row | `loaded` | select file |
| `files` | Back | `idle` | none |
| `files` | previous, next | `files` | none |
| `loaded` | Files | `files` | none |
| `loaded` | Start print | `print` | start |
| `print` | Pause | `pause` | pause |
| `print`, `pause` | Cancel | `confirm` | none |
| `pause` | Resume | `print` | resume |
| `confirm` | Go back | `print` or `pause` | none |
| `confirm` | Stop now | `cancel` | cancel |
| `done`, `cancel` | Dismiss | `idle` | none |
| `done`, `cancel` | Reprint | `loaded` | select file |
| `nohost` | Retry | `idle` in the mockup, real state in firmware | reconnect |

## Must keep

- Cancel always goes through `confirm`.
- Reprint and file rows never start a print. Only Start print does.
- Home never stops or pauses anything.
- No bed or nozzle temperatures.
- The printer state decides the screen, not the tap. After a tap show the button as pressed, send the command, and change screen when the bridge reports the new state.
- One tap = one command. Ignore more taps until the reply or a timeout.

## Values

- Time: under 1 min `45s`, under 1 h `13m`, else `1:24` (h:mm). Unknown: `--`.
- Clock, ETA, ENDS, DONE AT, STOPPED: 12 h `9:05 PM`, no zero in front. AM / PM is small, on the same line as the digits. In headers and sentences it has the normal size.
- ENDS, DONE AT, STOPPED use 26 px digits, so AM / PM fits. Durations keep 30 px.
- Home tile: `at 11:57 PM` when complete or cancelled, because `done at 11:57 PM` is too wide.
- Built-in screen: the header clock is left out if the title needs the space.
- `100%` is wider than `67%`. Check it fits.
- Long file name: one line, cut with `..`.
- No thumbnail: draw a simple cube icon in the box.

## Drawing on the ESP32

- Fonts: Noto Sans Bold for labels and buttons, Noto Sans Mono Bold for numbers. The browser font size in `ui_layout.json` is only a start. Match by eye with `screens/*.png`. The clock needs digits and `:` only.
- Redraw only what changed: values, bar, clock. Full redraw only on screen change.
- To stop flicker, draw each changed box in a small sprite, then push it.
- Print thumbnail box is 116x116 with a 1 px border, so the picture is 114x114 = about 25 KB in RGB565. Last job on `idle` is 72x72, file rows use 40x40.
- The display loads the PNG from the OctoPrint plugin, or from the G-code if the plugin has none, cuts the empty edges and shrinks it. No bridge.
- Touch areas: whole button. Home icon 44x32, but accept touches a little below it too.

## Built in firmware (31 Dec 2026)

All screens are built in `src/octoprint.cpp` and `src/hub.cpp`. Works on the real board, accepted by the user.

Behavior added:
- Command timeout is 5 s. No data for 10 s = `nohost`.
- Taps are ignored for 400 ms after a screen change.
- Previous and next wrap around.
- `nohost` with header NO PRINTER: OctoPrint answers, but the printer is off. Retry connects the printer.
- `files` shows the saved list at once, a new one loads in the background. `Loading files..` only if none is saved yet.
- Picture boxes show `Loading` (`...` in file rows) until the picture is there. Cube icon = no picture.
- Last job without a known time: only `Done` or `Stopped`.
- Dismiss and Back show `idle` on the display only. The printer state is not changed.
- Times of 10 h and more use the smaller number font in Big 1.

Added to the design, accepted with the UI:
- Pressed button: darker color. Pressed file row: gray background.
- Last job was cancelled: `Stopped at 2:57` in red on `idle`.
- Built-in screen without a job: clock and date.
- Tile gray is 101010 on the display, because 141414 looks greenish in 16-bit color.

## Adding a dashboard later

1. Replace its "Later" slot on `home` with a tile: name, state, one main value.
2. Give it its own screens with the same header and Home button.
3. Reuse the colors: cyan active, green good, orange warning, red error.
4. Give it its own timeout and "no data" state.

Design these screens before coding them. AdGuard and OpenWrt have no design yet.
