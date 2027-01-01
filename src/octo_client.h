// Real OctoPrint link. Plain C++: the network and clock come in through Env.
// Two loops, each in its own task, so a tap never waits for a download:
//   control(): commands and the print state.  media(): file list and pictures.
#pragma once
#include <functional>
#include <mutex>
#include "file_store.h"
#include "octo_tracker.h"
#include "octoprint.h"

struct Env {
  typedef std::function<bool(const uint8_t *, size_t)> Sink;  // return false to stop
  virtual ~Env() {}
  // Returns the HTTP status, or below 0 if there was no complete answer.
  virtual int http(const char *method, const std::string &path, const char *json, uint32_t timeoutMs, Sink sink) = 0;
  virtual uint32_t ms() = 0;
  virtual void sleep(uint32_t ms) = 0;
  virtual int minutes() = 0;                                  // wall clock, -1 = unknown
  virtual void log(const char *line) = 0;
  virtual void reconnect() {}                                 // Retry was pressed
};

class OctoClient : public OctoLink {
 public:
  explicit OctoClient(Env &e) : env(e) {}
  // Takes the big memory blocks. Call in setup(), before Wi-Fi starts. Not
  // earlier: before setup() the ESP32 has only part of its memory.
  // dir = folder in flash for the file list.
  void begin(const std::string &dir);
  // UI side
  void send(uint16_t id, OctoCmd cmd, int arg) override;
  bool poll(OctoStatus &out);                                 // true when there is something new
  // Task side, call in a loop
  void control();
  void media();

 private:
  typedef std::lock_guard<std::mutex> Lock;
  static const uint32_t POLL_MS = 2000, STALE_CMD_MS = 2500, LIST_AGE_MS = 60000;
  struct Cmd { uint16_t id = 0; OctoCmd cmd = OctoCmd::Retry; std::string path; int arg = 0; uint32_t at = 0; };

  bool refresh();                                             // GET /api/job
  void publishJob();
  void run(const Cmd &c);
  int post(const std::string &path, const char *json);
  void ack(uint16_t id);
  void fillJob(OctoJob &j, const FileInfo &f) const;
  void setLast(const FileInfo &f);                           // caller holds the lock
  void showPage(int page);                                    // caller holds the lock
  bool picture(const FileInfo &f, uint16_t *buf, int n);
  bool loadList();
  void loadJobInfo(const std::string &path);

  Env &env;
  std::mutex m;
  OctoStatus pub;
  bool fresh = false;
  Cmd cmd;
  bool hasCmd = false;

  OctoTracker track;                                          // control() only
  uint32_t polledAt = 0;
  bool polled = false;

  FileStore store;                                           // list in flash
  FileInfo row[4];                                           // files of the shown page
  FileInfo jobInfo, lastInfo;
  std::string jobPath, lastPath;
  bool lastSaved = false;                                    // last job is from before the restart
  bool known = false, active = true, listed = false, wantList = false;
  uint32_t listAt = 0, listTry = 0, infoAt = 0;
  int rowsVersion = 0, rowsDone = -1;
  std::string infoFor, lastPicFor;
  std::vector<uint16_t> pic114, pic72, pic40[4], picNew;
};
