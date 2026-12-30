#include "fake_octo.h"
#include <string.h>
#include "assets.h"

static const uint32_t REPLY_MS = 400;

static const struct { const char *file, *material, *filament; int32_t sec; const uint16_t *a, *b, *c; } FILES[] = {
  {"cable_clip_v3.gcode", "PLA", "3.2 m", 15120, th_clip114, th_clip72, th_clip40},
  {"fan_duct_left.gcode", "PETG", "7.8 m", 24000, th_duct114, th_duct72, th_duct40},
  {"drawer_knob_x4.gcode", "PLA", "1.9 m", 6900, th_knob114, th_knob72, th_knob40},
  {"spool_spacer.gcode", "PLA", "5.4 m", 12000, th_spool114, th_spool72, th_spool40},
  {"tool_holder_wall_mount_v12_final.gcode", "PETG", "48.6 m", 45240, nullptr, nullptr, nullptr},
  {"calibration_cube.gcode", "PLA", "1.2 m", 1560, th_knob114, th_knob72, th_knob40},
  {"hub_case_front.gcode", "PLA", "9.1 m", 17400, nullptr, nullptr, nullptr},
  {"hub_case_back.gcode", "PLA", "12.4 m", 22080, nullptr, nullptr, nullptr},
  {"hinge_pin.gcode", "TPU", "0.3 m", 540, th_duct114, th_duct72, th_duct40},
  {"desk_foot_x2.gcode", "TPU", "4.0 m", 10260, th_spool114, th_spool72, th_spool40},
};
static const int COUNT = sizeof FILES / sizeof FILES[0];

static OctoJob job(int i) {
  OctoJob j;
  snprintf(j.file, sizeof j.file, "%s", FILES[i].file);
  snprintf(j.material, sizeof j.material, "%s", FILES[i].material);
  snprintf(j.filament, sizeof j.filament, "%s", FILES[i].filament);
  j.estSec = FILES[i].sec;
  j.thumb114 = FILES[i].a;
  j.thumb72 = FILES[i].b;
  j.thumb40 = FILES[i].c;
  return j;
}

FakeOcto::FakeOcto() {  // same values as docs/ui_reference.html
  st.state = OctoState::Printing;
  st.job = st.last = job(0);
  st.lastSec = 15120;
  st.elapsedSec = 10080;
  st.leftSec = 5040;
  st.pct = 67;
  st.endMin = 23 * 60 + 57;
  loadPage(0);
}

void FakeOcto::loadPage(int p) {
  st.pages = (COUNT + 3) / 4;
  st.page = p;
  st.rows = 0;
  for (int i = p * 4; i < COUNT && st.rows < 4; i++) st.files[st.rows++] = job(i);
}

void FakeOcto::load(const OctoJob &j, const WallClock &clock) {
  OctoJob copy = j;
  st.state = OctoState::Loaded;
  st.job = copy;
  st.pct = 0;
  st.endMin = (clock.minutes + copy.estSec / 60) % 1440;
}

void FakeOcto::send(uint16_t id, OctoCmd c, int a) {
  if (c == OctoCmd::List) return;
  cmdId = id;
  cmd = c;
  arg = a;
  waiting = true;
  timing = false;
}

void FakeOcto::handle(OctoCmd c, int a, const WallClock &clock) {
  bool running = st.state == OctoState::Printing, paused = st.state == OctoState::Paused;
  switch (c) {
    case OctoCmd::Select: if (a >= 0 && a < COUNT && !running && !paused) load(job(a), clock); break;
    case OctoCmd::Reprint: if (!running && !paused) load(st.last, clock); break;
    case OctoCmd::Page: loadPage(a); break;
    case OctoCmd::Start:
      if (st.state != OctoState::Loaded) break;
      st.state = OctoState::Printing;
      st.elapsedSec = 0;
      st.leftSec = st.job.estSec;
      st.endMin = (clock.minutes + st.job.estSec / 60) % 1440;
      break;
    case OctoCmd::Pause: if (running) { st.state = OctoState::Paused; st.pausedSec = 0; } break;
    case OctoCmd::Resume:
      if (!paused) break;
      st.state = OctoState::Printing;
      st.endMin = (clock.minutes + st.leftSec / 60) % 1440;
      break;
    case OctoCmd::Cancel:
      if (!running && !paused) break;
      st.state = OctoState::Cancelled;
      st.endMin = clock.minutes;
      st.last = st.job;
      st.lastOk = false;
      st.lastSec = st.elapsedSec;
      break;
    case OctoCmd::Retry: case OctoCmd::List: break;
  }
}

bool FakeOcto::poll(uint32_t now, const WallClock &clock) {
  bool fresh = !started;
  if (!started) { started = true; lastTick = now; }
  if (waiting) {
    if (!timing) { timing = true; cmdAt = now; }
    if (now - cmdAt >= REPLY_MS) {
      waiting = false;
      if (cmd == OctoCmd::Retry) online = true;
      if (online) {
        handle(cmd, arg, clock);
        st.ack = cmdId;
        fresh = true;
      }
    }
  }
  while (now - lastTick >= 1000) {
    lastTick += 1000;
    fresh = true;
    if (st.state == OctoState::Paused) st.pausedSec += SPEED;
    if (st.state != OctoState::Printing) continue;
    st.elapsedSec += SPEED;
    st.leftSec -= SPEED;
    if (st.leftSec <= 0) {
      st.leftSec = 0;
      st.elapsedSec = st.job.estSec;
      st.state = OctoState::Done;
      st.endMin = clock.minutes;
      st.last = st.job;
      st.lastOk = true;
      st.lastSec = st.elapsedSec;
    }
    st.pct = (st.elapsedSec * 100 + st.job.estSec / 2) / st.job.estSec;
    if (st.state == OctoState::Printing && st.pct > 99) st.pct = 99;
  }
  if (fresh && online) st.heard++;
  return fresh && online;
}

WallClock FakeOcto::clockAt(uint32_t now) {
  static const char *DAY[] = {"Wed", "Thu", "Fri", "Sat", "Sun", "Mon", "Tue"};
  uint32_t m = 22 * 60 + 33 + now / 60000, d = m / 1440, date = 30 + d;
  WallClock c;
  c.minutes = m % 1440;
  snprintf(c.date, sizeof c.date, "%s %d %s", DAY[d % 7], (int)(date > 31 ? date - 31 : date), date > 31 ? "Jan" : "Dec");
  return c;
}
