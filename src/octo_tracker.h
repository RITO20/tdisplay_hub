// Turns OctoPrint's answers into the states of the UI. OctoPrint has no
// "complete" or "cancelled" state, so those are noticed here when a print ends.
#pragma once
#include "json_scan.h"
#include "octoprint.h"

class OctoTracker {
 public:
  // now = milliseconds, minutes = wall clock since midnight or -1
  void update(const JobInfo &j, uint32_t now, int minutes);
  void clearEnded() { ended = false; }       // a file was picked again
  OctoState state = OctoState::Offline;
  std::string path;
  int pct = 0, endMin = -1;
  int32_t leftSec = -1, elapsedSec = -1, pausedSec = -1;
  bool justEnded = false;                    // true on the update that saw the end

 private:
  void end(OctoState s, int minutes);
  bool first = true, active = false, finishing = false, ended = false, pauseSeen = false;
  OctoState endState = OctoState::Done;
  std::string endPath;
  uint32_t pausedAt = 0;
};

std::string materialOf(const std::string &path);  // from the file name, or "--"
