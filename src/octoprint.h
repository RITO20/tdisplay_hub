// OctoPrint dashboard: its data, home tile, screens and buttons.
// Knows nothing about where the data comes from (see OctoLink).
#pragma once
#include "ui.h"

enum class OctoState : uint8_t { Idle, Loaded, Printing, Paused, Done, Cancelled, Offline };
enum class OctoCmd : uint8_t { Select, Reprint, Start, Pause, Resume, Cancel, Page, Retry, List };

struct OctoJob {
  char file[80] = "";
  char filament[16] = "--", material[10] = "--";
  int32_t estSec = -1;
  const uint16_t *thumb114 = nullptr, *thumb72 = nullptr, *thumb40 = nullptr;
  bool thumbWait = false;   // picture is still loading
};

struct OctoStatus {
  OctoState state = OctoState::Idle;
  OctoJob job, last;
  bool lastOk = true;
  int32_t lastSec = -1;
  int pct = 0;
  int32_t leftSec = -1, elapsedSec = -1, pausedSec = -1;
  int endMin = -1;          // ENDS, ETA, DONE AT or STOPPED, minutes since midnight
  int page = 0, pages = 0, rows = 0;
  OctoJob files[4];
  uint32_t heard = 0;       // goes up with every real answer from OctoPrint
  uint16_t ack = 0;         // id of the last command that was handled
};

// FakeOcto (demo) or OctoClient (real). List has id 0 and needs no answer.
struct OctoLink {
  virtual ~OctoLink() {}
  virtual void send(uint16_t id, OctoCmd cmd, int arg) = 0;
};

enum class OctoScreen : uint8_t { Idle, Files, Loaded, Print, Pause, Confirm, Done, Cancel, NoHost };

class OctoPrint {
 public:
  static const uint32_t HOST_TIMEOUT = 10000, CMD_TIMEOUT = 5000;

  explicit OctoPrint(OctoLink &l) : link(l) {}
  void onStatus(const OctoStatus &s, uint32_t now, const WallClock &clock);
  void tick(uint32_t now);
  OctoScreen screen() const;
  void leave();                         // Home pressed: close Files and Cancel check
  void tap(int x, int y);               // body and bottom buttons, not the header
  void draw(Canvas &c, const WallClock &clock) const;
  void drawTile(Canvas &c) const;       // on the home screen
  void drawGlance(Canvas &c, const WallClock &clock) const;  // built-in 135x240 screen
  bool busy() const { return pending != 0; }

 private:
  enum Act : uint8_t { None, OpenFiles, Reprint, ToIdle, Prev, Next, Start, Pause, AskCancel,
                       Resume, GoBack, StopNow, Retry, Row0, Row1, Row2, Row3 };
  struct Btn { const char *label; const Icon *icon; Act act; uint16_t main; uint16_t fg; float grow; float x, w; };
  struct View;  // values of one job screen
  int buttons(Btn out[3]) const;
  View view() const;
  void run(Act a);
  void command(Act a, OctoCmd c, int arg = 0);

  OctoLink &link;
  OctoStatus st;
  bool seen = false, lost = true;
  uint32_t lastSeen = 0, sentAt = 0, nowMs = 0;
  int lastSeenMin = -1;
  bool files = false, confirm = false, showIdle = false;
  uint16_t pending = 0, nextId = 1;
  Act pendingAct = None;
};
