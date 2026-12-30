// All wiring in one place. LilyGO T-Display V1.1 (ESP32).
#pragma once

// ---- 2.8" module: ILI9341 + XPT2046, sharing one SPI bus (HSPI) ----
#define EXT_SCK      25  // SCK and T_CLK
#define EXT_MOSI     26  // SDI and T_DIN
#define EXT_MISO     39  // T_DO only. Leave SDO unconnected
#define EXT_CS       33
#define EXT_DC       27
#define EXT_RST      32
#define TOUCH_CS     22
#define TOUCH_IRQ    38  // input only pin, needs the module's own pull-up
// LED -> 3V, VCC -> 5V (J1 open), GND -> G

// ---- built-in 1.14" ST7789 (VSPI), fixed on the board ----
#define INT_SCK      18
#define INT_MOSI     19
#define INT_CS        5
#define INT_DC       16
#define INT_RST      23
#define INT_BL        4

// ---- board buttons, active low ----
#define BTN_CLEAR     0  // clear drawing
#define BTN_CAL      35  // recalibrate touch
