// tdisplay_hub firmware. Runs on fake data for now (fake_octo).
// Button 0: turn picture 180 degrees. Button 35: fake "host lost" on / off.
#include <Arduino.h>
#include <Preferences.h>
#include "displays.h"
#include "fake_octo.h"
#include "hub.h"

static const int STRIP = 40;
static uint16_t strip[240 * STRIP];

static ExtDisplay ext;
static IntDisplay mini;
static Preferences prefs;
static uint8_t rot = 2;
static FakeOcto printer;
static OctoPrint octo(printer);
static Hub hub(octo);

// Draws the screen strip by strip and sends only the strips that changed.
template <typename Draw>
static void render(lgfx::LGFX_Device &d, int w, int h, uint32_t *sums, Draw draw) {
  Canvas c(strip, w, STRIP);
  for (int y = 0, i = 0; y < h; y += STRIP, i++) {
    c.strip(y);
    draw(c);
    uint32_t sum = 2166136261u;
    for (int n = 0; n < w * STRIP; n++) sum = (sum ^ strip[n]) * 16777619u;
    if (sum == sums[i]) continue;
    sums[i] = sum;
    d.pushImage(0, y, w, STRIP, (const lgfx::rgb565_t *)strip);
  }
}

static uint32_t extSums[320 / STRIP], miniSums[240 / STRIP];

static void loadCalibration() {
  uint16_t cal[8];
  if (prefs.getBytesLength("cal") == sizeof cal) {
    prefs.getBytes("cal", cal, sizeof cal);
    ext.setTouchCalibrate(cal);
    return;
  }
  ext.setTextDatum(middle_center);
  ext.setFont(&fonts::Font4);
  ext.setTextColor(TFT_WHITE);
  ext.drawString("Tap each arrow", ext.width() / 2, ext.height() / 2);
  ext.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 24);
  prefs.putBytes("cal", cal, sizeof cal);
}

static bool pressed(int pin, bool &was) {  // once per press
  static uint32_t last = 0;
  bool now = digitalRead(pin) == LOW;
  bool hit = now && !was && millis() - last > 200;
  if (now != was) last = millis();
  was = now;
  return hit;
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_CLEAR, INPUT_PULLUP);
  pinMode(BTN_CAL, INPUT);
  prefs.begin("touch", false);
  rot = prefs.getUChar("rot", 2) == 0 ? 0 : 2;
  mini.init();
  mini.setRotation(0);
  mini.setBrightness(200);
  ext.init();
  ext.setRotation(rot);
  ext.fillScreen(TFT_BLACK);
  loadCalibration();
  Serial.printf("hub ready, free heap %u\n", (unsigned)ESP.getFreeHeap());
}

void loop() {
  static uint32_t lastDraw = 0;
  static bool was0 = false, was35 = false;
  uint32_t now = millis();

  hub.clock = FakeOcto::clockAt(now);
  if (printer.poll(now, hub.clock)) octo.onStatus(printer.st, now, hub.clock);
  hub.tick(now);

  int32_t x = 0, y = 0;
  bool down = ext.getTouch(&x, &y) > 0;
  hub.touch(down, x, y, now);

  if (pressed(BTN_CLEAR, was0)) {
    rot = rot == 2 ? 0 : 2;
    prefs.putUChar("rot", rot);
    ext.setRotation(rot);
    memset(extSums, 0, sizeof extSums);
  }
  if (pressed(BTN_CAL, was35)) printer.online = !printer.online;

  if (now - lastDraw >= 50) {
    lastDraw = now;
    render(ext, 240, 320, extSums, [](Canvas &c) { hub.draw(c); });
    render(mini, 135, 240, miniSums, [](Canvas &c) { c.clear(); hub.drawGlance(c); });
  }
  delay(8);
}
