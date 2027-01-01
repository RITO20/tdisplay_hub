// tdisplay_hub firmware. Real OctoPrint over Wi-Fi, settings from config.ini.
// Env "demo" (HUB_DEMO) runs on fake data: button 35 fakes "host lost".
// Button 0: turn picture 180 degrees.
#include <Arduino.h>
#include <Preferences.h>
#include <new>
#include "displays.h"
#include "hub.h"
#ifdef HUB_DEMO
#include "fake_octo.h"
#else
#include <LittleFS.h>
#include "esp_env.h"
#endif

static const int STRIP = 40;
static uint16_t strip[240 * STRIP];

static ExtDisplay ext;
static IntDisplay mini;
static Preferences prefs;
static uint8_t rot = 2;
#ifdef HUB_DEMO
static FakeOcto printer;
#else
static EspEnv espEnv;
static OctoClient printer(espEnv);
#endif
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

#ifndef HUB_DEMO
static void lowMemory(const char *task) {
  Serial.printf("[mem] low memory in %s, trying again\n", task);
  delay(500);
}
#endif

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
#ifndef HUB_DEMO
  if (!LittleFS.begin(true)) Serial.println("no flash storage");  // first start formats it
  printer.begin("/littlefs");  // big memory blocks first, then Wi-Fi
  espEnv.begin();
  // Out of memory must skip one round, not restart the board.
  xTaskCreatePinnedToCore([](void *) { for (;;) try { printer.control(); } catch (const std::bad_alloc &) { lowMemory("control"); } }, "control", 8192, nullptr, 2, nullptr, 0);
  xTaskCreatePinnedToCore([](void *) { for (;;) try { printer.media(); } catch (const std::bad_alloc &) { lowMemory("media"); } }, "media", 10240, nullptr, 1, nullptr, 0);
#endif
  Serial.printf("hub ready, free heap %u\n", (unsigned)ESP.getFreeHeap());
}

void loop() {
  static uint32_t lastDraw = 0;
  static bool was0 = false;
  uint32_t now = millis();

#ifdef HUB_DEMO
  hub.clock = FakeOcto::clockAt(now);
  if (printer.poll(now, hub.clock)) octo.onStatus(printer.st, now, hub.clock);
#else
  static OctoStatus status;
  hub.clock = espEnv.clock();
  if (printer.poll(status)) octo.onStatus(status, now, hub.clock);
#endif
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
#ifdef HUB_DEMO
  static bool was35 = false;
  if (pressed(BTN_CAL, was35)) printer.online = !printer.online;
#endif

  if (now - lastDraw >= 50) {
    lastDraw = now;
    render(ext, 240, 320, extSums, [](Canvas &c) { hub.draw(c); });
    render(mini, 135, 240, miniSums, [](Canvas &c) { c.clear(); hub.drawGlance(c); });
  }
  delay(8);
}
