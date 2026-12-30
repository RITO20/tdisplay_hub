// Touch calibration test for the 2.8" screen.
// 1 raw check -> 2 calibrate (4 targets) -> 3 measure error (5 targets) -> 4 draw pad
// Calibration is saved only if the measured error is small enough.
// Button 35: start again. Button 0: turn picture 180 degrees and start again.
#include <Arduino.h>
#include <Preferences.h>
#include "displays.h"

static const uint32_t CYAN = 0x00E0FFu, GREEN = 0x00FF66u, RED = 0xFF4040u,
                      ORANGE = 0xFFA500u, GREY = 0xA6A6A6u, WHITE = 0xFFFFFFu,
                      BLACK = 0x000000u;
static const int INSET = 24;         // calibration targets, px from the edge
static const int MAX_ERR = 10;       // px, UI buttons are 42 high
static const int MIN_SPAN = 1000;    // raw units a full screen must cover
static const int MAX_SKEW = 200;     // raw units the 4 taps may disagree
static const int BAR_H = 42;

static ExtDisplay ext;
static IntDisplay mini;
static Preferences prefs;
static uint8_t rot = 2;

struct Pt { int x, y; };

static void info(const char *title, const char *detail, uint32_t color) {
  Serial.printf("[%s] %s\n", title, detail);
  mini.fillScreen(BLACK);
  mini.fillRect(0, 0, mini.width(), 24, color);
  mini.setFont(&fonts::Font2);
  mini.setTextColor(BLACK);
  mini.drawString(title, 6, 4);
  mini.setTextColor(WHITE);
  mini.setCursor(0, 40);
  mini.println(detail);
}

static void text(const char *s, int y, uint32_t color = WHITE) {
  ext.setFont(&fonts::Font4);
  ext.setTextDatum(middle_center);
  ext.setTextColor(color, BLACK);
  ext.drawString(s, ext.width() / 2, y);
}

static void restart() {
  Serial.println("restart");
  Serial.flush();
  ESP.restart();
}

// Works on every screen, because every wait loop calls it.
static void checkButtons() {
  if (digitalRead(BTN_CAL) == LOW) {
    delay(20);
    if (digitalRead(BTN_CAL) == LOW) {
      while (digitalRead(BTN_CAL) == LOW) delay(10);
      restart();
    }
  }
  if (digitalRead(BTN_CLEAR) == LOW) {
    delay(20);
    if (digitalRead(BTN_CLEAR) == LOW) {
      while (digitalRead(BTN_CLEAR) == LOW) delay(10);
      prefs.putUChar("rot", rot == 2 ? 0 : 2);
      restart();
    }
  }
}

static bool rawTouch(Pt &p) {
  lgfx::touch_point_t t;
  if (ext.getTouchRaw(&t, 1) == 0) return false;
  p = {t.x, t.y};
  return true;
}

static void waitRelease() {
  Pt p;
  for (int up = 0; up < 10;) {
    up = rawTouch(p) ? 0 : up + 1;
    checkButtons();
    delay(10);
  }
}

// Waits for a steady press and returns the average raw position.
static Pt readTap() {
  waitRelease();
  while (true) {
    Pt p, lo = {99999, 99999}, hi = {-99999, -99999};
    long sx = 0, sy = 0;
    int n = 0;
    while (!rawTouch(p)) { checkButtons(); delay(5); }
    delay(60);  // let the finger settle
    for (; n < 16 && rawTouch(p); n++) {
      sx += p.x;  sy += p.y;
      lo = {min(lo.x, p.x), min(lo.y, p.y)};
      hi = {max(hi.x, p.x), max(hi.y, p.y)};
      delay(5);
    }
    if (n == 16 && hi.x - lo.x < 120 && hi.y - lo.y < 120) {
      return {(int)(sx / n), (int)(sy / n)};
    }
    checkButtons();
    delay(5);
  }
}

static void target(Pt p, uint32_t c) {
  ext.drawCircle(p.x, p.y, 10, c);
  ext.drawFastHLine(p.x - 16, p.y, 33, c);
  ext.drawFastVLine(p.x, p.y - 16, 33, c);
}

// Talks to the touch chip directly, on the same bus as the library.
// Command low bits "11" switch the IRQ output off, "00" switch it on again.
struct Probe { bool cmdOk; int x, y, z1, z2; };

static void touchSpi(uint8_t *d, size_t n) {
  lgfx::spi::beginTransaction(HSPI_HOST, 1000000, 0);
  lgfx::gpio_lo(TOUCH_CS);
  lgfx::spi::readBytes(HSPI_HOST, d, n);
  lgfx::gpio_hi(TOUCH_CS);
  lgfx::spi::endTransaction(HSPI_HOST);
}

// Only useful while the screen is pressed (IRQ LOW).
static Probe probe() {
  uint8_t d[12] = {0xD3, 0, 0, 0x93, 0, 0, 0xB3, 0, 0, 0xC3, 0, 0};
  touchSpi(d, sizeof d);
  delayMicroseconds(200);
  bool off = digitalRead(TOUCH_IRQ) == HIGH;  // chip obeyed "IRQ off"
  uint8_t on[4] = {0x80, 0, 0, 0};
  touchSpi(on, 3);
  delayMicroseconds(200);
  bool back = digitalRead(TOUCH_IRQ) == LOW;  // chip obeyed "IRQ on"
  auto v = [&](int i) { return ((d[i] << 8 | d[i + 1]) >> 3) & 0xFFF; };
  return {off && back, v(1), v(4), v(7), v(10)};
}

static void line(const char *s, int y, uint32_t c) {
  ext.setTextPadding(236);
  text(s, y, c);
  ext.setTextPadding(0);
}

static void rawCheck() {
  info("1 RAW", "Hold the big\nscreen 3 seconds", ORANGE);
  ext.fillScreen(BLACK);
  text("Hold the screen", 25);
  uint32_t last = 0;
  int pressed = 0, good = 0, cmd = 0, flat = 0;  // counted while IRQ is LOW
  for (int held = 0; held < 40;) {
    Pt p;
    bool down = rawTouch(p);
    bool irq = digitalRead(TOUCH_IRQ) == LOW;
    held = down ? held + 1 : 0;
    char b[48];
    if (irq) {
      Probe q = probe();
      pressed++;
      good += down;
      cmd += q.cmdOk;
      flat += (q.x < 20 && q.y < 20) || (q.x > 4075 && q.y > 4075);
      if (millis() - last > 150) {
        snprintf(b, sizeof b, "X%d Y%d", q.x, q.y);
        line(b, 135, WHITE);
        snprintf(b, sizeof b, "Z%d Z%d", q.z1, q.z2);
        line(b, 165, WHITE);
        Serial.printf("x=%d y=%d z1=%d z2=%d cmd=%d lib=%d\n", q.x, q.y, q.z1,
                      q.z2, q.cmdOk, down);
      }
    }
    if (millis() - last > 150) {
      last = millis();
      if (down) snprintf(b, sizeof b, "raw %d, %d", p.x, p.y);
      else snprintf(b, sizeof b, "raw --");
      line(b, 65, down ? GREEN : GREY);
      line(irq ? "IRQ LOW" : "IRQ HIGH", 95, irq ? GREEN : GREY);
      if (pressed >= 50) {
        bool cmdOk = cmd * 2 > pressed, isFlat = flat * 2 > pressed;
        snprintf(b, sizeof b, "CMD %d%% RAW %d%%", cmd * 100 / pressed,
                 good * 100 / pressed);
        line(b, 205, WHITE);
        const char *v1, *v2;
        if (good * 10 > pressed * 9) { v1 = "Reads OK"; v2 = "keep holding"; }
        else if (!isFlat) { v1 = "Data is bad"; v2 = "send me X Y Z"; }
        else if (cmdOk) { v1 = "No data back"; v2 = "check T_DO 39"; }
        else { v1 = "Chip not hearing"; v2 = "CS22 DIN26 CLK25"; }
        line(v1, 250, ORANGE);
        line(v2, 280, ORANGE);
        Serial.printf("verdict: %s, %s (cmd %d raw %d flat %d of %d)\n", v1, v2,
                      cmd, good, flat, pressed);
        pressed = good = cmd = flat = 0;
      }
    }
    checkButtons();
    delay(20);
  }
}

// Fills cal in the LovyanGFX setTouchCalibrate() format: raw x,y at the corners
// (0,0) (0,bottom) (right,0) (right,bottom), all seen in rotation 0.
static bool calibrate(uint16_t cal[8]) {
  info("2 CALIBRATE", "Tap the middle\nof 4 targets.\nPen is best", ORANGE);
  const int W = ext.width(), H = ext.height();
  const int L = INSET, R = W - 1 - INSET, T = INSET, B = H - 1 - INSET;
  const Pt pos[4] = {{L, T}, {L, B}, {R, T}, {R, B}};
  Pt raw[4];
  for (int i = 0; i < 4; i++) {
    ext.fillScreen(BLACK);
    char b[24];
    snprintf(b, sizeof b, "Tap target %d / 4", i + 1);
    text(b, H / 2);
    target(pos[i], CYAN);
    raw[i] = readTap();
    target(pos[i], GREEN);
    Serial.printf("cal target %d,%d raw %d,%d\n", pos[i].x, pos[i].y, raw[i].x, raw[i].y);
  }
  waitRelease();

  float maxSpan[2];
  for (int a = 0; a < 2; a++) {
    float v[4];
    for (int i = 0; i < 4; i++) v[i] = a ? raw[i].y : raw[i].x;
    float mid = (v[0] + v[1] + v[2] + v[3]) / 4;
    float perX = (v[2] + v[3] - v[0] - v[1]) / (2.0f * (R - L));
    float perY = (v[1] + v[3] - v[0] - v[2]) / (2.0f * (B - T));
    float skew = fabsf(v[0] + v[3] - v[1] - v[2]);
    maxSpan[a] = max(fabsf(perX) * W, fabsf(perY) * H);
    Serial.printf("raw %c: span %.0f skew %.0f\n", a ? 'y' : 'x', maxSpan[a], skew);
    if (skew > MAX_SKEW || maxSpan[a] < MIN_SPAN) return false;
    for (int i = 0; i < 4; i++) {
      float x = (i & 2) ? W - 1 : 0, y = (i & 1) ? H - 1 : 0;
      if (rot == 2) { x = W - 1 - x; y = H - 1 - y; }
      float c = mid + perX * (x - (W - 1) / 2.0f) + perY * (y - (H - 1) / 2.0f);
      cal[i * 2 + a] = (uint16_t)constrain(lroundf(c), 0L, 4095L);
    }
  }
  return true;
}

// Taps on fresh targets. Returns the largest error in px.
static int verify() {
  info("3 CHECK", "Tap 5 targets.\nError is measured", ORANGE);
  const int W = ext.width(), H = ext.height();
  const Pt pos[5] = {{W / 2, H / 2}, {W / 4, H / 4}, {W * 3 / 4, H / 4},
                     {W / 4, H * 3 / 4}, {W * 3 / 4, H * 3 / 4}};
  int worst = 0;
  for (int i = 0; i < 5; i++) {
    ext.fillScreen(BLACK);
    char b[24];
    snprintf(b, sizeof b, "Check %d / 5", i + 1);
    text(b, 24);
    target(pos[i], CYAN);
    Pt r = readTap();
    lgfx::touch_point_t t;
    t.x = r.x;
    t.y = r.y;
    ext.convertRawXY(&t, 1);
    int err = lroundf(hypotf(t.x - pos[i].x, t.y - pos[i].y));
    worst = max(worst, err);
    Serial.printf("check target %d,%d got %d,%d error %d px\n",
                  pos[i].x, pos[i].y, t.x, t.y, err);
    ext.fillCircle(t.x, t.y, 3, err <= MAX_ERR ? GREEN : RED);
    snprintf(b, sizeof b, "error %d px", err);
    text(b, H - 24, err <= MAX_ERR ? GREEN : RED);
    waitRelease();
    delay(500);
  }
  return worst;
}

static void drawPad() {
  const int W = ext.width(), y = ext.height() - BAR_H;
  ext.fillScreen(BLACK);
  ext.fillRect(0, y, W / 2 - 3, BAR_H, CYAN);
  ext.fillRect(W / 2 + 3, y, W / 2 - 3, BAR_H, ORANGE);
  ext.setFont(&fonts::Font4);
  ext.setTextDatum(middle_center);
  ext.setTextColor(BLACK);
  ext.drawString("CLEAR", W / 4, y + BAR_H / 2);
  ext.drawString("REDO", W * 3 / 4, y + BAR_H / 2);
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_CLEAR, INPUT_PULLUP);
  pinMode(BTN_CAL, INPUT);
  pinMode(TOUCH_IRQ, INPUT);
  prefs.begin("touch", false);
  rot = prefs.getUChar("rot", 2) == 0 ? 0 : 2;
  mini.init();
  mini.setRotation(0);
  mini.setBrightness(200);
  ext.init();
  ext.setRotation(rot);

  rawCheck();
  while (true) {
    uint16_t cal[8];
    char b[48];
    bool ok = calibrate(cal);
    if (ok) {
      ext.setTouchCalibrate(cal);
      int worst = verify();
      ok = worst <= MAX_ERR;
      snprintf(b, sizeof b, "Max error %d px\nLimit %d px", worst, MAX_ERR);
    } else {
      snprintf(b, sizeof b, "Bad taps.\nTap target middle");
    }
    if (ok) ok = prefs.putBytes("cal", cal, sizeof cal) == sizeof cal;
    info(ok ? "PASS, SAVED" : "FAIL, NOT SAVED", b, ok ? GREEN : RED);
    ext.fillScreen(BLACK);
    text(ok ? "PASS" : "FAIL", 110, ok ? GREEN : RED);
    text(ok ? "Saved" : "Not saved", 145);
    text(ok ? "Tap to draw" : "Tap to retry", 200, GREY);
    if (ok) {
      Serial.printf("cal = {%u,%u, %u,%u, %u,%u, %u,%u}\n", cal[0], cal[1], cal[2],
                    cal[3], cal[4], cal[5], cal[6], cal[7]);
    }
    readTap();
    waitRelease();
    if (ok) break;
  }
  drawPad();
}

void loop() {
  static bool wasDown = false;
  int32_t x, y;
  bool down = ext.getTouch(&x, &y) > 0;
  if (down) {
    if (!wasDown) Serial.printf("tap %ld,%ld\n", (long)x, (long)y);
    if (y < ext.height() - BAR_H) {
      if (y < ext.height() - BAR_H - 3) ext.fillCircle(x, y, 2, 0xFFFF00u);
    } else if (!wasDown) {
      if (x < ext.width() / 2) drawPad();
      else restart();
    }
  }
  wasDown = down;
  checkButtons();
  delay(5);
}
