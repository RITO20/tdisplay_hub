#include "octo_tracker.h"
#include <ctype.h>
#include <string.h>

static bool starts(const std::string &s, const char *p) { return s.compare(0, strlen(p), p) == 0; }

void OctoTracker::end(OctoState s, int minutes) {
  ended = justEnded = true;
  endState = s;
  endPath = path;
  endMin = minutes;
  active = false;
  if (s == OctoState::Done) pct = 100;
}

void OctoTracker::update(const JobInfo &j, uint32_t now, int minutes) {
  const std::string &s = j.state;
  justEnded = false;
  bool pausing = starts(s, "Paus");
  bool running = starts(s, "Printing") || starts(s, "Starting") || starts(s, "Resuming") ||
                 starts(s, "Finishing") || starts(s, "Sending") || starts(s, "Transfer");
  if (running || pausing) {
    if (!active) { finishing = false; elapsedSec = -1; }
    ended = false;
    finishing = finishing || starts(s, "Finishing");
    path = j.path;
    pct = j.completion < 0 ? 0 : (int)j.completion;
    if (pct > 99) pct = 99;
    leftSec = j.left;
    if (j.printTime >= 0) elapsedSec = j.printTime;
    endMin = minutes < 0 || leftSec < 0 ? -1 : (minutes + leftSec / 60) % 1440;
    if (pausing) {
      if (state != OctoState::Paused) { pauseSeen = active; pausedAt = now; }
      pausedSec = pauseSeen ? (int32_t)((now - pausedAt) / 1000) : -1;
    }
    state = pausing ? OctoState::Paused : OctoState::Printing;
    active = true;
  } else if (starts(s, "Cancelling")) {
    if (active) end(OctoState::Cancelled, minutes);
    if (ended) state = endState;
  } else if (starts(s, "Operational")) {
    if (active) {
      if (j.printTime > elapsedSec) elapsedSec = j.printTime;
      end(finishing || j.completion >= 99.95f ? OctoState::Done : OctoState::Cancelled, minutes);
    } else if (first && !j.path.empty() && j.completion >= 99.95f) {  // finished before the hub started
      path = j.path;
      elapsedSec = j.printTime;
      end(OctoState::Done, -1);
      justEnded = false;
    }
    if (ended && j.path != endPath) ended = false;
    path = j.path;
    if (ended) state = endState;
    else {
      state = path.empty() ? OctoState::Idle : OctoState::Loaded;
      pct = 0;
      endMin = leftSec = elapsedSec = -1;
    }
  } else {  // Offline, Closed, Error, Connecting ...
    active = ended = false;
    state = OctoState::Offline;
  }
  first = false;
}

std::string materialOf(const std::string &path) {
  static const char *NAMES[] = {"PETG", "PLA", "TPU", "ABS", "ASA", "PC", "PA"};
  std::string up;
  for (char c : path) up += toupper((unsigned char)c);
  for (const char *n : NAMES) {
    size_t len = strlen(n);
    for (size_t i = up.find(n); i != std::string::npos; i = up.find(n, i + 1)) {
      bool left = i == 0 || !isalpha((unsigned char)up[i - 1]);
      bool right = i + len >= up.size() || !isalpha((unsigned char)up[i + len]);
      if (left && right) return n;
    }
  }
  return "--";
}
