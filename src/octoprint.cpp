#include "octoprint.h"
#include <string.h>
#include "assets.h"

// ---- state ----

void OctoPrint::onStatus(const OctoStatus &s, uint32_t now, const WallClock &clock) {
  bool stateChanged = !seen || s.state != st.state;
  bool jobChanged = strcmp(s.job.file, st.job.file) != 0;
  bool canStop = s.state == OctoState::Printing || s.state == OctoState::Paused;
  if (stateChanged || jobChanged) showIdle = files = false;
  if (!canStop) confirm = false;
  if (pending && s.ack == pending) {
    if (pendingAct == Reprint || pendingAct >= Row0) showIdle = files = false;
    pending = 0;
  }
  if (!seen || s.heard != st.heard) {  // a failed command alone is no sign of life
    lost = false;
    lastSeen = now;
    lastSeenMin = clock.minutes;
  }
  st = s;
  seen = true;
  nowMs = now;
}

void OctoPrint::tick(uint32_t now) {
  nowMs = now;
  if (now - lastSeen > HOST_TIMEOUT) lost = true;
  if (lost) files = confirm = false;
  if (pending && now - sentAt > CMD_TIMEOUT) pending = 0;
}

OctoScreen OctoPrint::screen() const {
  if (lost) return OctoScreen::NoHost;
  if (confirm) return OctoScreen::Confirm;
  if (files) return OctoScreen::Files;
  if (showIdle) return OctoScreen::Idle;
  switch (st.state) {
    case OctoState::Loaded: return OctoScreen::Loaded;
    case OctoState::Printing: return OctoScreen::Print;
    case OctoState::Paused: return OctoScreen::Pause;
    case OctoState::Done: return OctoScreen::Done;
    case OctoState::Cancelled: return OctoScreen::Cancel;
    case OctoState::Offline: return OctoScreen::NoHost;
    default: return OctoScreen::Idle;
  }
}

void OctoPrint::leave() { files = confirm = false; }

void OctoPrint::command(Act a, OctoCmd c, int arg) {
  pending = nextId++;
  if (!nextId) nextId = 1;  // 0 means "nothing pending"
  pendingAct = a;
  sentAt = nowMs;
  link.send(pending, c, arg);
}

void OctoPrint::run(Act a) {
  if (pending) return;  // one tap = one command
  switch (a) {
    case OpenFiles: files = true; link.send(0, OctoCmd::List, 0); break;
    case ToIdle: files = false; showIdle = true; break;  // Back and Dismiss
    case AskCancel: confirm = true; break;
    case GoBack: confirm = false; break;
    case Reprint: if (st.last.file[0]) command(a, OctoCmd::Reprint); break;
    case Prev: if (st.pages > 1) command(a, OctoCmd::Page, (st.page + st.pages - 1) % st.pages); break;
    case Next: if (st.pages > 1) command(a, OctoCmd::Page, (st.page + 1) % st.pages); break;
    case Start: command(a, OctoCmd::Start); break;
    case Pause: command(a, OctoCmd::Pause); break;
    case Resume: command(a, OctoCmd::Resume); break;
    case StopNow: command(a, OctoCmd::Cancel); break;
    case Retry: command(a, OctoCmd::Retry); break;
    case Row0: case Row1: case Row2: case Row3:
      if (a - Row0 < st.rows) command(a, OctoCmd::Select, st.page * 4 + a - Row0);
      break;
    case None: break;
  }
}

void OctoPrint::tap(int x, int y) {
  if (y >= 264) {
    Btn b[3];
    int n = buttons(b);
    for (int i = 0; i < n; i++)
      if (x >= b[i].x - 3 && x < b[i].x + b[i].w + 3) return run(b[i].act);
  } else if (screen() == OctoScreen::Files && y >= 32) {
    run((Act)(Row0 + (y - 32) / 58));
  }
}

// ---- drawing ----

struct OctoPrint::View {
  const char *title;
  uint16_t accent;
  const char *la = "", *lb = "";
  Str a{}, b{};
  int bar = 0, n = 0;
  struct { const char *label; Str val; } stat[3];
  void add(const char *l, Str v) { stat[n].label = l; stat[n++].val = v; }
};

static Str str(const char *s) { Str r; snprintf(r.s, sizeof r.s, "%s", s); return r; }
static Str pctStr(int p) { Str r; snprintf(r.s, sizeof r.s, "%d%%", p); return r; }

OctoPrint::View OctoPrint::view() const {
  View v;
  int pct = st.pct < 0 ? 0 : st.pct > 100 ? 100 : st.pct;
  v.bar = pct;
  switch (screen()) {
    case OctoScreen::Idle: v.title = "READY"; v.accent = col::white; break;
    case OctoScreen::Files: v.title = "FILES"; v.accent = col::white; break;
    case OctoScreen::Confirm: v.title = "CANCEL PRINT"; v.accent = col::red; break;
    case OctoScreen::NoHost: v.title = lost ? "NO HOST" : "NO PRINTER"; v.accent = col::red; break;
    case OctoScreen::Loaded:
      v.title = "LOADED"; v.accent = col::cyan; v.bar = 0;
      v.la = "EST TIME"; v.a = fmtTime(st.job.estSec);
      v.lb = "ENDS"; v.b = fmtClock(st.endMin);
      v.add("FILAMENT", str(st.job.filament)); v.add("MATERIAL", str(st.job.material));
      break;
    case OctoScreen::Print:
      v.title = "PRINTING"; v.accent = col::cyan;
      v.la = "DONE"; v.a = pctStr(pct);
      v.lb = "LEFT"; v.b = fmtTime(st.leftSec);
      v.add("ETA", fmtClock(st.endMin)); v.add("ELAPSED", fmtTime(st.elapsedSec));
      v.add("FILAMENT", str(st.job.filament));
      break;
    case OctoScreen::Pause:
      v.title = "PAUSED"; v.accent = col::orange;
      v.la = "DONE"; v.a = pctStr(pct);
      v.lb = "PAUSED"; v.b = fmtTime(st.pausedSec);
      v.add("LEFT", fmtTime(st.leftSec)); v.add("ELAPSED", fmtTime(st.elapsedSec));
      v.add("FILAMENT", str(st.job.filament));
      break;
    case OctoScreen::Done:
      v.title = "COMPLETE"; v.accent = col::green; v.bar = 100;
      v.la = "TOTAL"; v.a = fmtTime(st.elapsedSec);
      v.lb = "DONE AT"; v.b = fmtClock(st.endMin);
      v.add("FILAMENT", str(st.job.filament)); v.add("MATERIAL", str(st.job.material));
      break;
    case OctoScreen::Cancel:
      v.title = "CANCELLED"; v.accent = col::red;
      v.la = "RAN FOR"; v.a = fmtTime(st.elapsedSec);
      v.lb = "STOPPED"; v.b = fmtClock(st.endMin);
      v.add("REACHED", pctStr(pct)); v.add("MATERIAL", str(st.job.material));
      break;
  }
  return v;
}

int OctoPrint::buttons(Btn o[3]) const {
  int n = 0;
  auto main = [&](const char *l, const Icon &i, uint16_t c, Act a, float g = 1) { o[n++] = {l, &i, a, c, col::black, g, 0, 0}; };
  auto alt = [&](const char *l, const Icon &i, Act a, uint16_t fg = col::white, float g = 1) { o[n++] = {l, &i, a, 0, fg, g, 0, 0}; };
  switch (screen()) {
    case OctoScreen::Idle: main("Files", ic_files, col::white, OpenFiles); alt("Reprint", ic_again, Reprint); break;
    case OctoScreen::Files: alt("Back", ic_back, ToIdle, col::white, 1.6f); alt("", ic_back, Prev); alt("", ic_next, Next); break;
    case OctoScreen::Loaded: alt("Files", ic_back, OpenFiles); main("Start print", ic_play, col::cyan, Start, 1.6f); break;
    case OctoScreen::Print: main("Pause", ic_pause, col::cyan, Pause); alt("Cancel", ic_stop, AskCancel, col::cancelText); break;
    case OctoScreen::Pause: main("Resume", ic_play, col::orange, Resume); alt("Cancel", ic_stop, AskCancel, col::cancelText); break;
    case OctoScreen::Confirm: alt("Go back", ic_back, GoBack); main("Stop now", ic_stop, col::red, StopNow); break;
    case OctoScreen::Done: main("Dismiss", ic_ok, col::green, ToIdle); alt("Reprint", ic_again, Reprint); break;
    case OctoScreen::Cancel: alt("Dismiss", ic_ok, ToIdle); alt("Reprint", ic_again, Reprint); break;
    case OctoScreen::NoHost: main("Retry", ic_again, col::red, Retry); break;
  }
  // Same as the HTML: 8 px per button (padding and border), the rest shared by grow.
  float sum = 0, x = 8, free = 224 - 6 * (n - 1) - 8 * n;
  for (int i = 0; i < n; i++) sum += o[i].grow;
  for (int i = 0; i < n; i++) {
    o[i].x = x;
    o[i].w = free * o[i].grow / sum + 8;
    x += o[i].w + 6;
  }
  return n;
}

static uint16_t darker(uint16_t c) { return (c >> 1) & 0x7BEF; }

static void bar(Canvas &c, int x, int y, int w, int h, int pad, int pct, uint16_t color) {
  c.box(x, y, w, h, 0, col::barLine, col::black);
  int in = w - 2 * pad;
  c.fill(x + pad, y + pad, (in * pct + 50) / 100, h - 2 * pad, color);
}

static void thumb(Canvas &c, int x, int y, int n, const uint16_t *px, const Icon &none, bool wait, int alpha = 255) {
  if (px) c.image(x, y, n, px, alpha, col::tile);
  else {
    c.fill(x, y, n, n, col::tile);
    if (wait) {
      const char *t = n < 60 ? "..." : "Loading";
      c.text(x + (n - textWidth(med13, t)) / 2, y + n / 2 - 9, t, med13, col::label);
    } else {
      c.icon(x + (n - none.w) / 2, y + (n - none.h) / 2, none, col::line);
    }
  }
}

void OctoPrint::draw(Canvas &c, const WallClock &clock) const {
  OctoScreen s = screen();
  View v = view();
  char t[64];

  // Header
  c.fill(0, 0, 240, 32, v.accent);
  c.fill(43, 0, 1, 32, col::black);
  c.icon(12, 6, ic_home, col::black);
  if (s == OctoScreen::Files) snprintf(t, sizeof t, "FILES %d/%d", st.pages ? st.page + 1 : 0, st.pages);
  else snprintf(t, sizeof t, "%s", v.title);
  c.text(52, 6.75f, t, bold13, col::black, 0.5f);
  c.textRight(232, 6.75f, fmtClock(clock.minutes), mono13, col::black);

  if (v.la[0]) {  // loaded, print, pause, done, cancel
    bool dim = s == OctoScreen::Pause || s == OctoScreen::Cancel;
    c.box(8, 40, 116, 116, 0, col::divider, col::tile);
    thumb(c, 9, 41, 114, st.job.thumb114, ic_cube48, st.job.thumbWait, dim ? 115 : 255);
    if (s == OctoScreen::Pause) {
      c.fill(52, 79, 10, 38, col::orange);
      c.fill(70, 79, 10, 38, col::orange);
    }
    c.text(133, 40.5f, v.la, bold11, col::label);
    if (textWidth(mono38, v.a, -1) <= 100) c.text(133, 51.5f, v.a, mono38, col::white, -1);
    else c.text(133, 57, v.a, mono30, col::white, -1);  // 10 h and more
    c.text(133, 104, v.lb, bold11, col::label);
    if (hasAmPm(v.b)) c.time(133, 120, v.b, mono26, bold11, v.accent, -1);
    else c.text(133, 117.5f, v.b, mono30, v.accent, -1);
    c.textCut(8, 169, 224, st.job.file, med12, col::file);
    bar(c, 8, 188, 224, 16, 3, v.bar, v.accent);
    c.fill(8, 218, 224, 1, col::divider);
    float w[3], x = 8, gap = 224;
    for (int i = 0; i < v.n; i++) {
      float a = textWidth(bold10, v.stat[i].label), b = timeWidth(mono17, bold10, v.stat[i].val);
      w[i] = a > b ? a : b;
      gap -= w[i];
    }
    for (int i = 0; i < v.n; i++) {
      c.text(x, 224.5f, v.stat[i].label, bold10, col::label);
      c.time(x, 237.5f, v.stat[i].val, mono17, bold10, col::white);
      x += w[i] + gap / (v.n - 1);
    }
  } else if (s == OctoScreen::Idle) {
    c.time(8, 35, fmtClock(clock.minutes), mono66, bold18, col::white, -3);
    c.text(8, 123, clock.date, bold18, col::file);
    c.fill(8, 174, 224, 1, col::divider);
    thumb(c, 8, 184, 72, st.last.thumb72, ic_cube32, st.last.thumbWait);
    c.text(89, 194.5f, "LAST JOB", bold10, col::label);
    c.textCut(89, 208.5f, 143, st.last.file[0] ? st.last.file : "--", med14, col::white);
    if (st.last.file[0]) {
      if (st.lastSec < 0) snprintf(t, sizeof t, "%s", st.lastOk ? "Done" : "Stopped");
      else snprintf(t, sizeof t, "%s %s", st.lastOk ? "Done in" : "Stopped at", fmtTime(st.lastSec).s);
      c.text(89, 227.5f, t, bold13, st.lastOk ? col::green : col::red);
    }
  } else if (s == OctoScreen::Files) {
    if (!st.rows) c.text(16, 51.5f, "Loading files..", med14, col::file);
    for (int i = 0; i < st.rows; i++) {
      const OctoJob &f = st.files[i];
      int y = 32 + i * 58;
      if (pending && pendingAct == Row0 + i) c.fill(0, y, 240, 57, col::divider);
      c.fill(0, y + 57, 240, 1, col::divider);
      thumb(c, 8, y + 8, 40, f.thumb40, ic_cube20, f.thumbWait);
      Str time = fmtTime(f.estSec);
      float tw = textWidth(mono16, time);
      strncpy(t, f.file, sizeof t - 1);
      t[sizeof t - 1] = 0;
      if (char *dot = strrchr(t, '.')) *dot = 0;  // list shows names without .gcode
      c.textCut(57, y + 11.5f, 232 - tw - 9 - 57, t, med14, col::white);
      snprintf(t, sizeof t, "%s, %s", f.material, f.filament);
      c.text(57, y + 30.5f, t, med11, col::label);
      c.textRight(232, y + 17.75f, time, mono16, col::cyan);
    }
  } else if (s == OctoScreen::Confirm) {
    c.text(16, 99, "Stop this print?", bold24, col::white);
    c.textCut(16, 138, 208, st.job.file, med14, col::file);
    snprintf(t, sizeof t, "%d%% done.", v.bar);
    c.text(16, 157, t, med14, col::file);
    c.text(16, 176, "You can't resume after this.", med14, col::file);
  } else if (!lost) {  // OctoPrint answers, but the printer is off
    c.icon(16, 68, ic_warn, col::red);
    c.text(16, 144.5f, "Printer offline", bold20, col::white);
    c.text(16, 171.5f, "OctoPrint is running", med13, col::file);
    c.text(16, 190.5f, "Turn the printer on", med13, col::file);
    c.text(16, 209.5f, "Then tap Retry", med13, col::file);
  } else {  // NoHost
    c.icon(16, 68, ic_warn, col::red);
    c.text(16, 144.5f, "OctoPrint lost", bold20, col::white);
    uint32_t sec = (nowMs - lastSeen) / 1000;
    if (sec < 120) snprintf(t, sizeof t, "No data for %d s", (int)sec);
    else snprintf(t, sizeof t, "No data for %d min", (int)(sec / 60));
    c.text(16, 171.5f, t, med13, col::file);
    snprintf(t, sizeof t, "Last seen %s", fmtClock(lastSeenMin).s);
    c.text(16, 190.5f, t, med13, col::file);
    c.text(16, 209.5f, "Check Pi and link", med13, col::file);
  }

  // Bottom buttons
  Btn b[3];
  int n = buttons(b);
  for (int i = 0; i < n; i++) {
    bool down = pending && pendingAct == b[i].act;
    int x = (int)(b[i].x + 0.5f), w = (int)(b[i].x + b[i].w + 0.5f) - x;
    uint16_t bg = b[i].main ? b[i].main : down ? col::line : col::tile;
    if (down && b[i].main) bg = darker(bg);
    c.box(x, 270, w, 42, 4, b[i].main ? bg : col::line, bg);
    bool hasText = b[i].label[0];
    float tw = hasText ? textWidth(bold15, b[i].label) + 5 : 0;
    float ix = b[i].x + (b[i].w - 16 - tw) / 2;
    c.icon((int)(ix + 0.5f), 283, *b[i].icon, b[i].fg);
    if (hasText) c.text(ix + 21, 280.75f, b[i].label, bold15, b[i].fg);
  }
}

void OctoPrint::drawTile(Canvas &c) const {
  View v = view();
  c.box(8, 121, 224, 102, 4, v.accent, col::tile);
  c.text(17, 129.25f, "OctoPrint", bold15, col::white);
  c.textRight(223, 132.25f, v.title, bold11, v.accent);
  if (v.la[0]) {
    c.text(17, 152.25f, v.a, mono30, col::white, -1);
    char t[40];
    OctoScreen s = screen();
    bool ended = s == OctoScreen::Done || s == OctoScreen::Cancel;  // the title says which one
    snprintf(t, sizeof t, "%s ", ended ? "AT" : v.lb);
    for (char *p = t; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
    float w = textWidth(mono16, t) + timeWidth(mono16, bold11, v.b);
    c.time(c.text(223 - w, 167.25f, t, mono16, v.accent), 167.25f, v.b, mono16, bold11, v.accent);
    bar(c, 17, 202, 206, 12, 3, v.bar, v.accent);
  } else {
    c.text(17, 175.5f, lost ? "No data. Tap to check." : st.state == OctoState::Offline ? "Printer is off." : "Idle. Tap to pick a file.", med14, col::file);
  }
}

void OctoPrint::drawGlance(Canvas &c, const WallClock &clock) const {
  View v = view();
  c.fill(0, 0, 135, 22, v.accent);
  c.text(7, 3.25f, v.title, bold11, col::black);
  Str now = fmtClock(clock.minutes);
  if (textWidth(bold11, v.title) + textWidth(mono11, now) <= 117) c.textRight(128, 3.25f, now, mono11, col::black);
  if (!v.la[0]) {  // nothing to show: clock only
    c.time(7, 66, now, mono32, bold11, col::white, -1);
    c.text(7, 115, clock.date, bold16, col::file);
    return;
  }
  Str p = pctStr(v.bar);
  if (textWidth(mono64, p, -3) <= 124) c.text(7, 20.5f, p, mono64, col::white, -3);
  else c.text(7, 38, p, mono38, col::white, -1);  // 100%
  bar(c, 7, 113, 121, 16, 3, v.bar, v.accent);
  c.text(7, 139.5f, v.lb, bold11, col::label);
  c.time(7, 150.5f, v.b, mono32, bold11, v.accent, -1);
  c.fill(7, 202, 121, 1, col::divider);
  const char *l = v.stat[0].label;
  c.text(7, 215, l, bold11, col::label);
  c.time(128 - timeWidth(mono19, bold11, v.stat[0].val), 206.5f, v.stat[0].val, mono19, bold11, col::white);
}
