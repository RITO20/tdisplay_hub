// Reads JSON piece by piece without keeping it in memory.
// OctoPrint's file list is over 4 MB, the ESP32 has about 0.2 MB free.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>

class JsonScan {
 public:
  virtual ~JsonScan() {}
  void feed(const char *p, size_t n) { while (n--) step(*p++); }

 protected:
  static const int MAX = 10;                       // deeper levels are ignored
  virtual void value(const char *v, bool isString) = 0;
  virtual void objStart() {}
  virtual void objEnd() {}
  bool key(int level, const char *k) const;        // key now open in container "level"
  int depth = 0;                                   // open containers
  bool isArray(int level) const { return level < MAX && lv[level].arr; }

 private:
  void step(char c);
  void flush();
  void add(char c) { if (len < (int)sizeof buf - 1) buf[len++] = c; }
  void addUtf8(uint32_t u);
  struct { char key[24]; bool arr; } lv[MAX];
  char buf[200];
  int len = 0, hexLeft = 0;
  uint32_t hex = 0, high = 0;
  bool inStr = false, esc = false, afterColon = false;
};

struct JobInfo {  // GET /api/job
  std::string state, path;
  float completion = -1;
  int32_t printTime = -1, left = -1;
};

class JobScan : public JsonScan {
 public:
  JobInfo job;
 protected:
  void value(const char *v, bool isString) override;
};

struct FileInfo {
  std::string path;
  uint32_t date = 0;
  int32_t estSec = -1, filamentMm = -1;
  bool thumb = false;
  uint32_t lastDate = 0;                           // last print of this file
  int32_t lastSec = -1;
  bool lastOk = false;
};

// Small version for the list: hundreds of these stay in memory.
struct FileRec {
  std::unique_ptr<char[]> path;
  uint32_t date;
  int32_t estSec, filamentMm;
  bool thumb;
  explicit FileRec(const FileInfo &f);
  FileInfo info() const;
};

// Keeps the newest files of the list, sorted newest first after finish().
class FileScan : public JsonScan {
 public:
  static const size_t KEEP = 300;
  explicit FileScan(bool single = false) : one(single) { files.reserve(single ? 1 : KEEP); }
  std::vector<FileRec> files;
  FileInfo last;                                   // most recently printed (or the single file)
  void finish();
 protected:
  void value(const char *v, bool isString) override;
  void objStart() override;
  void objEnd() override;
 private:
  bool in(const char *a, const char *b = nullptr, const char *c = nullptr) const;
  bool one, machine = false, local = false;
  int scope = -1;
  FileInfo f;
};
