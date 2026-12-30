// T-Display V1.1 + 2.8" ILI9341 / XPT2046 wiring test (single file)
#include <Arduino.h>
#include <Preferences.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ---- 2.8" module ----
#define EXT_SCK   25  // SCK + T_CLK
#define EXT_MOSI  26  // SDI + T_DIN
#define EXT_MISO  39  // T_DO only
#define EXT_CS    33
#define EXT_DC    27
#define EXT_RST   32
#define TOUCH_CS  22
#define TOUCH_IRQ 38
// ---- buttons ----
#define BTN_FLIP  0   // turn picture 180 degrees (saved)
#define BTN_CAL   35  // recalibrate touch

// This module has long and short axis swapped, so toggle the MV bit.
struct Panel_Hub28 : public lgfx::Panel_ILI9341 {
 protected:
  uint8_t getMadCtl(uint8_t r) const override {
    return lgfx::Panel_ILI9341::getMadCtl(r) ^ MAD_MV;
  }
};

class ExtDisplay : public lgfx::LGFX_Device {
  lgfx::Bus_SPI _bus;
  Panel_Hub28 _panel;
  lgfx::Touch_XPT2046 _touch;

 public:
  ExtDisplay() {
    auto b = _bus.config();
    b.spi_host = HSPI_HOST;
    b.freq_write = 20000000;
    b.freq_read = 8000000;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = EXT_SCK;
    b.pin_mosi = EXT_MOSI;
    b.pin_miso = EXT_MISO;
    b.pin_dc = EXT_DC;
    _bus.config(b);
    _panel.setBus(&_bus);

    auto p = _panel.config();
    p.pin_cs = EXT_CS;
    p.pin_rst = EXT_RST;
    p.pin_busy = -1;
    p.panel_width = 240;
    p.panel_height = 320;
    p.readable = false;
    p.invert = false;
    p.rgb_order = true;  // red and blue were swapped
    p.bus_shared = true;
    _panel.config(p);

    auto t = _touch.config();
    t.x_min = 300;
    t.x_max = 3900;
    t.y_min = 300;
    t.y_max = 3900;
    t.pin_int = -1;
    t.bus_shared = true;
    t.spi_host = HSPI_HOST;
    t.freq = 1000000;
    t.pin_sclk = EXT_SCK;
    t.pin_mosi = EXT_MOSI;
    t.pin_miso = EXT_MISO;
    t.pin_cs = TOUCH_CS;
    _touch.config(t);
    _panel.setTouch(&_touch);
    setPanel(&_panel);
  }
};

// Built-in 1.14" ST7789
class IntDisplay : public lgfx::LGFX_Device {
  lgfx::Bus_SPI _bus;
  lgfx::Panel_ST7789 _panel;
  lgfx::Light_PWM _light;

 public:
  IntDisplay() {
    auto b = _bus.config();
    b.spi_host = VSPI_HOST;
    b.freq_write = 40000000;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = 18;
    b.pin_mosi = 19;
    b.pin_miso = -1;
    b.pin_dc = 16;
    _bus.config(b);
    _panel.setBus(&_bus);

    auto p = _panel.config();
    p.pin_cs = 5;
    p.pin_rst = 23;
    p.pin_busy = -1;
    p.panel_width = 135;
    p.panel_height = 240;
    p.offset_x = 52;
    p.offset_y = 40;
    p.readable = false;
    p.invert = true;
    p.bus_shared = false;
    _panel.config(p);

    auto l = _light.config();
    l.pin_bl = 4;
    l.freq = 12000;
    l.pwm_channel = 7;
    _light.config(l);
    _panel.setLight(&_light);
    setPanel(&_panel);
  }
};

static ExtDisplay ext;
static IntDisplay mini;
static Preferences prefs;
static uint8_t rot = 2;  // 2 = upright as in your video, 0 = 180 degrees
static const int CLEAR_H = 48;

static void step(const char *title, const char *detail, uint32_t color) {
  Serial.printf("[%s] %s\n", title, detail);
  mini.fillScreen(TFT_BLACK);
  mini.fillRect(0, 0, mini.width(), 24, color);
  mini.setFont(&fonts::Font2);
  mini.setTextColor(TFT_BLACK);
  mini.drawString(title, 6, 4);
  mini.setTextColor(TFT_WHITE);
  mini.setCursor(0, 40);
  mini.println(detail);
}

static bool flipPressed() {
  if (digitalRead(BTN_FLIP) == HIGH) return false;
  delay(20);
  if (digitalRead(BTN_FLIP) == HIGH) return false;
  while (digitalRead(BTN_FLIP) == LOW) delay(10);
  rot = rot == 2 ? 0 : 2;
  prefs.putUChar("rot", rot);
  ext.setRotation(rot);
  return true;
}

static void colorTest() {
  static const struct { const char *name; uint32_t bg, fg; } C[] = {
    {"RED",   0xFF0000u, 0xFFFFFFu},
    {"GREEN", 0x00FF00u, 0x000000u},
    {"BLUE",  0x0000FFu, 0xFFFFFFu},
    {"WHITE", 0xFFFFFFu, 0x000000u},
  };
  ext.setFont(&fonts::FreeSansBold18pt7b);
  ext.setTextDatum(middle_center);
  for (auto &c : C) {
    step("COLOR", c.name, c.bg);
    ext.fillScreen(c.bg);
    ext.setTextColor(c.fg);
    ext.drawString(c.name, ext.width() / 2, ext.height() / 2);
    delay(900);
  }
}

static void testCard() {
  ext.fillScreen(TFT_BLACK);
  ext.drawRect(0, 0, ext.width(), ext.height(), TFT_WHITE);
  ext.setTextDatum(top_center);
  ext.setTextColor(TFT_WHITE);
  ext.setFont(&fonts::FreeSansBold12pt7b);
  ext.drawString("DISPLAY OK", ext.width() / 2, 20);
  static const uint32_t bars[] = {0x00E0FFu, 0x00FF66u, 0xFFA500u, 0xFF4040u};
  for (int i = 0; i < 4; i++) ext.fillRect(20 + i * 50, 60, 50, 50, bars[i]);
  ext.setFont(&fonts::Font4);
  ext.drawString("Press the screen", ext.width() / 2, 140);
  ext.setTextDatum(top_left);
  ext.setTextColor(TFT_WHITE, TFT_BLACK);
}

// Shows raw touch values until the screen is held for about 0.5 s.
static void waitTouch() {
  step("TOUCH", "Press the big\nscreen\n\nUpside down?\nPress BTN 0", 0xFFA500u);
  int held = 0;
  uint32_t lastDraw = 0;
  lgfx::touch_point_t p;
  while (held < 25) {
    if (flipPressed()) testCard();
    bool down = ext.getTouchRaw(&p, 1) > 0;
    bool irq = digitalRead(TOUCH_IRQ) == LOW;
    held = down ? held + 1 : 0;
    if (millis() - lastDraw > 100) {
      lastDraw = millis();
      char b[32];
      ext.setTextPadding(200);
      if (down) snprintf(b, sizeof b, "raw %d, %d", p.x, p.y);
      else      snprintf(b, sizeof b, "raw --");
      ext.drawString(b, 20, 200);
      snprintf(b, sizeof b, "IRQ %s", irq ? "LOW" : "HIGH");
      ext.drawString(b, 20, 235);
      ext.setTextPadding(0);
      if (down) Serial.printf("raw x=%d y=%d irq=%s\n", p.x, p.y, irq ? "LOW" : "HIGH");
    }
    delay(20);
  }
  while (ext.getTouchRaw(&p, 1) > 0) delay(20);
  delay(300);
}

static void calibrate() {
  step("CALIBRATE", "Tap the 4 corner\narrows", 0xFFA500u);
  uint16_t cal[8];
  ext.fillScreen(TFT_BLACK);
  ext.setTextDatum(middle_center);
  ext.setFont(&fonts::Font4);
  ext.setTextColor(TFT_WHITE);
  ext.drawString("Tap each arrow", ext.width() / 2, ext.height() / 2);
  ext.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 24);
  prefs.putBytes("cal", cal, sizeof cal);
}

static void drawPad() {
  ext.fillScreen(TFT_BLACK);
  int y = ext.height() - CLEAR_H;
  ext.fillRect(0, y, ext.width(), CLEAR_H, 0x00E0FFu);
  ext.setTextDatum(middle_center);
  ext.setFont(&fonts::FreeSansBold12pt7b);
  ext.setTextColor(TFT_BLACK);
  ext.drawString("CLEAR", ext.width() / 2, y + CLEAR_H / 2);
  step("ALL OK", "Draw on screen\n\nBTN 0: flip\nBTN 35: calibrate", 0x00FF66u);
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_FLIP, INPUT_PULLUP);
  pinMode(BTN_CAL, INPUT);
  pinMode(TOUCH_IRQ, INPUT);
  prefs.begin("touch", false);
  rot = prefs.getUChar("rot", 2);

  mini.init();
  mini.setRotation(0);
  mini.setBrightness(200);
  step("BOOT", "Built-in screen OK", 0xFFFFFFu);

  ext.init();
  ext.setRotation(rot);
  colorTest();
  testCard();
  waitTouch();

  uint16_t cal[8];
  if (prefs.getBytesLength("cal") == sizeof cal) {
    prefs.getBytes("cal", cal, sizeof cal);
    ext.setTouchCalibrate(cal);
  } else {
    calibrate();
  }
  drawPad();
}

void loop() {
  static bool wasDown = false;
  int32_t x, y;
  bool down = ext.getTouch(&x, &y);
  if (down) {
    if (y < ext.height() - CLEAR_H) ext.fillCircle(x, y, 3, TFT_YELLOW);
    else if (!wasDown) drawPad();
    if (!wasDown) Serial.printf("tap x=%ld y=%ld\n", (long)x, (long)y);
  }
  wasDown = down;

  if (flipPressed()) drawPad();
  if (digitalRead(BTN_CAL) == LOW) {
    while (digitalRead(BTN_CAL) == LOW) delay(10);
    calibrate();
    drawPad();
  }
  delay(5);
}