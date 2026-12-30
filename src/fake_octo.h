// Fake printer and fake clock. Replace with the Pi link later.
// Print time runs 60x: 1 real second = 1 print minute.
#pragma once
#include "octoprint.h"

class FakeOcto : public OctoLink {
 public:
  static const int SPEED = 60;
  bool online = true;

  FakeOcto();
  void send(uint16_t id, OctoCmd cmd, int arg) override;
  // True when a new status is ready.
  bool poll(uint32_t now, const WallClock &clock);
  static WallClock clockAt(uint32_t now);  // starts at Wed 30 Dec 22:33
  OctoStatus st;

 private:
  void handle(OctoCmd cmd, int arg, const WallClock &clock);
  void load(const OctoJob &j, const WallClock &clock);
  void loadPage(int page);
  uint32_t lastTick = 0, cmdAt = 0;
  uint16_t cmdId = 0;
  OctoCmd cmd = OctoCmd::Retry;
  int arg = 0;
  bool started = false, waiting = false, timing = false;
};
