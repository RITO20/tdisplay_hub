#include "hub.h"
#include "assets.h"

// After a screen change taps are ignored for a moment, so a double tap on
// Cancel can not hit Stop now.
static const uint32_t GUARD_MS = 400;

void Hub::tick(uint32_t now) {
  octo.tick(now);
  if (screenId() != shown) { shown = screenId(); shownAt = now; }
}

void Hub::touch(bool down, int x, int y, uint32_t now) {
  if (!down) {
    downCount = 0;
    if (upCount < 4) upCount++;
    if (upCount == 4) used = false;  // short dropouts do not count as a release
    return;
  }
  upCount = 0;
  if (downCount < 2) downCount++;
  if (used || downCount < 2) return;
  used = true;
  tick(now);
  if (now - shownAt < GUARD_MS) return;
  tap(x, y);
  tick(now);
}

void Hub::tap(int x, int y) {
  if (home) {
    if (y >= 121 && y < 223) home = false;  // OctoPrint tile
    return;
  }
  if (x < 50 && y < 32 + (octo.screen() == OctoScreen::Files ? 4 : 14)) {
    octo.leave();
    home = true;
    return;
  }
  octo.tap(x, y);
}

static void later(Canvas &c, int x, const char *name) {
  c.box(x, 244, 109, 68, 4, col::line, col::black, true);
  c.text(x + 9, 252.5f, name, bold14, col::label);
  c.text(x + 9, 288, "Later", med11, col::label);
}

void Hub::draw(Canvas &c) const {
  c.clear();
  if (!home) { octo.draw(c, clock); return; }
  c.time(8, -3.5f, fmtClock(clock.minutes), mono66, bold18, col::white, -3);
  c.text(8, 78.5f, clock.date, bold16, col::file);
  octo.drawTile(c);
  later(c, 8, "AdGuard");
  later(c, 123, "OpenWrt");
}
