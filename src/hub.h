// Home screen and navigation between dashboards.
#pragma once
#include "octoprint.h"

class Hub {
 public:
  explicit Hub(OctoPrint &o) : octo(o) {}
  WallClock clock;
  bool home = true;

  void tick(uint32_t now);
  // Call often with the current touch. Acts once per press.
  void touch(bool down, int x, int y, uint32_t now);
  void draw(Canvas &c) const;
  void drawGlance(Canvas &c) const { octo.drawGlance(c, clock); }

 private:
  void tap(int x, int y);
  int screenId() const { return home ? -1 : (int)octo.screen(); }
  OctoPrint &octo;
  int shown = -1;
  uint32_t shownAt = 0;
  uint8_t downCount = 0, upCount = 0;
  bool used = false;
};
