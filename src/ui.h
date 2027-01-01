// Shared by all dashboards: colors, wall clock, time format.
#pragma once
#include <stdio.h>
#include "canvas.h"

// 0x141414 turns greenish in RGB565, 0x101010 is the nearest real gray.
namespace col {
constexpr uint16_t black = rgb(0x000000), white = rgb(0xFFFFFF), cyan = rgb(0x00E0FF),
                   green = rgb(0x00FF66), orange = rgb(0xFFA500), red = rgb(0xFF4040),
                   cancelText = rgb(0xFF6B6B), label = rgb(0xA6A6A6), file = rgb(0xD6D6D6),
                   tile = rgb(0x101010), line = rgb(0x5A5A5A), divider = rgb(0x333333),
                   barLine = rgb(0x7B7D7B);
}

struct WallClock {
  int minutes = -1;       // since midnight, -1 = unknown
  char date[16] = "";     // "Wed 30 Dec"
};

struct Str { char s[24]; operator const char *() const { return s; } };

inline Str fmtClock(int minutes) {  // 12 h, 9:05 PM
  Str r;
  if (minutes < 0) snprintf(r.s, sizeof r.s, "--:--");
  else snprintf(r.s, sizeof r.s, "%d:%02d %s", (minutes / 60 + 11) % 12 + 1, minutes % 60,
                minutes / 60 % 24 < 12 ? "AM" : "PM");
  return r;
}

inline Str fmtTime(int32_t sec) {  // 45s, 13m, 1:24, unknown --
  Str r;
  if (sec < 0) snprintf(r.s, sizeof r.s, "--");
  else if (sec < 60) snprintf(r.s, sizeof r.s, "%ds", (int)sec);
  else if (sec < 3600) snprintf(r.s, sizeof r.s, "%dm", (int)(sec / 60));
  else snprintf(r.s, sizeof r.s, "%d:%02d", (int)(sec / 3600), (int)(sec / 60 % 60));
  return r;
}
