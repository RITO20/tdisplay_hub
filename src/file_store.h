// OctoPrint's file list in flash, newest first, so it does not fill the memory.
// Memory holds 12 bytes per file, everything else is read when a page is shown.
// Also keeps the small pictures of the last 5 pages. Plain stdio, runs on a PC too.
#pragma once
#include <stdio.h>
#include "json_scan.h"

class FileStore {
 public:
  static const size_t KEEP = 300;                  // newest files of the list
  static const int PICS = 20, PIC_BYTES = 40 * 40 * 2;  // 5 pages with 4 files
  ~FileStore() { if (out) fclose(out); }
  bool begin(const std::string &dir);              // true = there is a saved list
  size_t size() const { return index.size(); }
  bool get(size_t n, FileInfo &f) const;
  FileInfo last;                                   // most recently printed file

  // New list: start, add every file, finish. The old one stays until commit.
  bool start();
  void add(const FileInfo &f);
  bool finish(const FileInfo &lastPrinted);
  bool commit();                                   // true = the list is different now

  bool getPic(const FileInfo &f, uint16_t *buf);
  void putPic(const FileInfo &f, const uint16_t *buf);  // replaces the one not used for longest

 private:
  struct Ent { uint32_t date, off, sum; };
  struct Rec { uint32_t date; int32_t estSec, filamentMm; uint8_t thumb, len; };
  struct Tail { Rec rec; uint32_t lastDate; int32_t lastSec; uint8_t lastOk; char path[200]; uint32_t count, magic; };
  static const uint32_t MAGIC = 0x4C495332;
  std::string file(const char *name) const { return dir + "/" + name; }
  std::string picFile(int i) const;
  static uint32_t picKey(const FileInfo &f);
  bool load();

  std::string dir;
  std::vector<Ent> index, fresh;
  FileInfo freshLast;
  FILE *out = nullptr;
  uint32_t off = 0;
  bool bad = false;
  uint32_t key[PICS] = {0}, used[PICS] = {0}, clock = 0;
};
