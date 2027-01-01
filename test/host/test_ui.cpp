// Runs the real UI code on a PC: checks the button flow and writes pictures.
// Run: test/host/run.sh [output folder]
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../../src/fake_octo.h"
#include "../../src/hub.h"

static int fails = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Rig {
  FakeOcto fake; OctoPrint octo{fake}; Hub hub{octo}; uint32_t t = 0;
  bool frozen = false;
  Rig() { run(600); }
  void step(bool d = false, int x = 0, int y = 0) {
    t += 10;
    hub.clock = FakeOcto::clockAt(t);
    if (fake.poll(t, hub.clock) && !frozen) octo.onStatus(fake.st, t, hub.clock);
    hub.tick(t);
    hub.touch(d, x, y, t);
  }
  void run(int ms) { for (int i = 0; i < ms; i += 10) step(); }
  void press(int x, int y) { for (int i = 0; i < 8; i++) step(true, x, y); for (int i = 0; i < 6; i++) step(); }
  void tap(int x, int y, int wait = 900) { press(x, y); run(wait); }
  OctoScreen at() { return octo.screen(); }
};
static const int L = 60, R = 180, B = 290;

static std::string out;
template <typename F> static void save(const char *name, int w, int h, F f) {
  if (out.empty()) return;
  static uint16_t buf[240 * 40];
  FILE *fp = fopen((out + "/" + name + ".ppm").c_str(), "wb");
  if (!fp) { perror("ppm"); exit(1); }
  fprintf(fp, "P6 %d %d 255\n", w, h);
  Canvas c(buf, w, 40);
  for (int y = 0; y < h; y += 40) {
    c.strip(y); c.clear(); f(c);
    for (int i = 0; i < w * 40; i++) {
      int r = buf[i] >> 11, g = buf[i] >> 5 & 63, b = buf[i] & 31;
      unsigned char p[3] = {(unsigned char)(r << 3 | r >> 2), (unsigned char)(g << 2 | g >> 4), (unsigned char)(b << 3 | b >> 2)};
      fwrite(p, 1, 3, fp);
    }
  }
  fclose(fp);
}
static void shot(Rig &r, const char *n) { save(n, 240, 320, [&](Canvas &c) { r.hub.draw(c); }); }

int main(int argc, char **argv) {
  if (argc > 1) out = argv[1];
  CHECK(std::string(fmtTime(45)) == "45s"); CHECK(std::string(fmtTime(780)) == "13m");
  CHECK(std::string(fmtTime(5040)) == "1:24"); CHECK(std::string(fmtTime(-1)) == "--");
  CHECK(std::string(fmtClock(5)) == "12:05 AM"); CHECK(std::string(fmtClock(719)) == "11:59 AM");
  CHECK(std::string(fmtClock(720)) == "12:00 PM"); CHECK(std::string(fmtClock(1265)) == "9:05 PM");
  CHECK(std::string(fmtClock(1445)) == "12:05 AM"); CHECK(std::string(fmtClock(-1)) == "--:--");
  {
    Rig r;
    CHECK(r.hub.home); shot(r, "home");
    save("glance", 135, 240, [&](Canvas &c) { r.hub.drawGlance(c); });
    r.tap(120, 280); CHECK(r.hub.home);                       // "Later" slots do nothing
    r.tap(120, 170); CHECK(!r.hub.home && r.at() == OctoScreen::Print); 
    r.tap(20, 40); CHECK(r.hub.home && r.fake.st.state == OctoState::Printing);  // home never stops it
    r.tap(120, 170); 
    r.tap(R, B); CHECK(r.at() == OctoScreen::Confirm && r.fake.st.state == OctoState::Printing); shot(r, "confirm");
    r.tap(L, B); CHECK(r.at() == OctoScreen::Print);           // Go back
    r.press(L, B); CHECK(r.at() == OctoScreen::Print && r.octo.busy()); shot(r, "pressed");  // waits for the printer
    r.run(900); CHECK(r.at() == OctoScreen::Pause); r.run(3000); shot(r, "pause");
    r.tap(R, B); CHECK(r.at() == OctoScreen::Confirm); r.tap(L, B); CHECK(r.at() == OctoScreen::Pause);
    r.tap(L, B); CHECK(r.at() == OctoScreen::Print);           // Resume
    r.press(R, B); r.press(R, B); r.run(900);                  // double tap must not reach Stop now
    CHECK(r.at() == OctoScreen::Confirm && r.fake.st.state == OctoState::Printing);
    r.tap(R, B); CHECK(r.at() == OctoScreen::Cancel); shot(r, "cancel");
    r.tap(L, B); CHECK(r.at() == OctoScreen::Idle); shot(r, "idle_stopped");
    r.tap(R, B); CHECK(r.at() == OctoScreen::Loaded); shot(r, "loaded");  // Reprint only loads
    r.run(5000); CHECK(r.fake.st.state == OctoState::Loaded);
    r.tap(L, B); CHECK(r.at() == OctoScreen::Files); shot(r, "files");
    r.tap(50, B); CHECK(r.at() == OctoScreen::Idle);           // Back
    r.tap(L, B); r.tap(200, B); CHECK(r.fake.st.page == 1); shot(r, "files2");
    r.tap(120, 60); CHECK(r.at() == OctoScreen::Loaded); shot(r, "loaded_long");
    r.tap(R, B); CHECK(r.at() == OctoScreen::Print);           // Start print
    r.tap(R, B); shot(r, "confirm_long"); r.tap(R, B); CHECK(r.at() == OctoScreen::Cancel);
    r.tap(L, B); r.tap(L, B); r.tap(200, B); r.tap(200, B); CHECK(r.fake.st.page == 0);  // pages wrap
    r.tap(120, 60); CHECK(r.at() == OctoScreen::Loaded);       // same file as page 1 row 1
    r.tap(L, B); r.tap(120, 60); CHECK(r.at() == OctoScreen::Loaded);  // picking the loaded file again works
  }
  {
    Rig r; r.tap(120, 170); r.fake.st.elapsedSec = 10080; r.fake.st.leftSec = 5040; r.fake.st.pct = 67; r.fake.st.heard++;
    r.octo.onStatus(r.fake.st, r.t, r.hub.clock); shot(r, "print");
    {                                                          // widest values must fit
      OctoStatus w = r.fake.st; w.endMin = 1438; w.elapsedSec = 45240; w.leftSec = 45240; strcpy(w.job.filament, "123.4 m");
      OctoPrint o{r.fake}; WallClock k = r.hub.clock; k.minutes = 1438; Hub h{o}; h.clock = k;
      const struct { OctoState s; const char *n; } all[] = {{OctoState::Printing, "print"}, {OctoState::Loaded, "loaded"}, {OctoState::Done, "done"}, {OctoState::Cancelled, "cancel"}};
      for (auto &a : all) {
        w.state = a.s; w.job.estSec = 45240; w.heard++; o.onStatus(w, r.t, k);
        std::string n = std::string("wide_") + a.n;
        h.home = false; save(n.c_str(), 240, 320, [&](Canvas &c) { h.draw(c); });
        h.home = true; save((n + "_home").c_str(), 240, 320, [&](Canvas &c) { h.draw(c); });
        save((n + "_glance").c_str(), 135, 240, [&](Canvas &c) { h.drawGlance(c); });
      }
    }
    r.tap(R, B); r.run(90000); CHECK(r.at() == OctoScreen::Done); shot(r, "done");  // finished while asking
    save("glance_done", 135, 240, [&](Canvas &c) { r.hub.drawGlance(c); });
    r.tap(20, 10); shot(r, "home_done"); r.tap(120, 170); 
    r.tap(L, B); CHECK(r.at() == OctoScreen::Idle); shot(r, "idle"); r.run(3000); CHECK(r.at() == OctoScreen::Idle);
    r.tap(20, 10); shot(r, "home_idle"); r.tap(120, 170);
    save("glance_idle", 135, 240, [&](Canvas &c) { r.hub.drawGlance(c); });
    r.fake.online = false; r.run(9000); CHECK(r.at() == OctoScreen::Idle);
    r.run(5000); CHECK(r.at() == OctoScreen::NoHost); shot(r, "nohost");
    r.tap(20, 10); shot(r, "home_nohost"); r.tap(120, 170);
    r.tap(120, B); CHECK(r.at() != OctoScreen::NoHost);         // Retry
  }
  {
    Rig r; r.tap(120, 170); r.frozen = true;                    // printer never answers
    r.press(L, B); CHECK(r.octo.busy()); r.run(5200); CHECK(!r.octo.busy() && r.at() == OctoScreen::Print);
  }
  printf("%d checks, %d failed\n", checks, fails);
  return fails != 0;
}
