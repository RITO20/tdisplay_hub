#include "json_scan.h"
#include <algorithm>
#include <stdlib.h>
#include <string.h>

bool JsonScan::key(int l, const char *k) const {
  return l >= 0 && l < depth && l < MAX && !lv[l].arr && strcmp(lv[l].key, k) == 0;
}

void JsonScan::addUtf8(uint32_t u) {
  if (u >= 0xD800 && u < 0xDC00) { high = u; return; }
  if (u >= 0xDC00 && u < 0xE000 && high) u = 0x10000 + ((high - 0xD800) << 10) + (u - 0xDC00);
  high = 0;
  if (u < 0x80) add(u);
  else if (u < 0x800) { add(0xC0 | u >> 6); add(0x80 | (u & 63)); }
  else if (u < 0x10000) { add(0xE0 | u >> 12); add(0x80 | (u >> 6 & 63)); add(0x80 | (u & 63)); }
  else { add(0xF0 | u >> 18); add(0x80 | (u >> 12 & 63)); add(0x80 | (u >> 6 & 63)); add(0x80 | (u & 63)); }
}

void JsonScan::flush() {  // end of a number, true, false or null
  if (!len) return;
  buf[len] = 0;
  len = 0;
  if (strcmp(buf, "null")) value(buf, false);
}

void JsonScan::step(char c) {
  if (inStr) {
    if (hexLeft) {
      hex = hex << 4 | (c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
      if (!--hexLeft) addUtf8(hex);
    } else if (esc) {
      esc = false;
      if (c == 'u') { hexLeft = 4; hex = 0; }
      else add(c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c);
    } else if (c == '\\') {
      esc = true;
    } else if (c == '"') {
      inStr = false;
      buf[len] = 0;
      len = 0;
      int l = depth - 1;
      if (l >= 0 && l < MAX && !lv[l].arr && !afterColon) {
        strncpy(lv[l].key, buf, sizeof lv[l].key - 1);
        lv[l].key[sizeof lv[l].key - 1] = 0;
      } else if (l < MAX) {
        value(buf, true);
      }
    } else {
      add(c);
    }
    return;
  }
  switch (c) {
    case '"': inStr = true; len = 0; break;
    case '{': case '[':
      if (depth < MAX) { lv[depth].arr = c == '['; lv[depth].key[0] = 0; }
      depth++;
      afterColon = false;
      if (c == '{') objStart();
      break;
    case '}': case ']':
      flush();
      if (c == '}') objEnd();
      if (depth) depth--;
      break;
    case ':': afterColon = true; break;
    case ',': flush(); afterColon = false; break;
    case ' ': case '\n': case '\r': case '\t': flush(); break;
    default: add(c);
  }
}

// ---- /api/job ----

void JobScan::value(const char *v, bool) {
  if (depth == 1 && key(0, "state")) job.state = v;
  else if (depth == 3 && key(0, "job") && key(1, "file") && key(2, "path")) job.path = v;
  else if (depth == 2 && key(0, "progress")) {
    if (key(1, "completion")) job.completion = atof(v);
    else if (key(1, "printTime")) job.printTime = atof(v);
    else if (key(1, "printTimeLeft")) job.left = atof(v);
  }
}

// ---- /api/files ----

FileRec::FileRec(const FileInfo &f)
    : path(new char[f.path.size() + 1]), date(f.date), estSec(f.estSec), filamentMm(f.filamentMm), thumb(f.thumb) {
  strcpy(path.get(), f.path.c_str());
}

FileInfo FileRec::info() const {
  FileInfo f;
  f.path = path.get();
  f.date = date;
  f.estSec = estSec;
  f.filamentMm = filamentMm;
  f.thumb = thumb;
  return f;
}

bool FileScan::in(const char *a, const char *b, const char *c) const {
  int n = c ? 3 : b ? 2 : 1;
  return depth == scope + n && key(scope, a) && (!b || key(scope + 1, b)) && (!c || key(scope + 2, c));
}

void FileScan::objStart() {
  int d = depth - 1;  // level of the new object
  bool item = d >= 2 && isArray(d - 1) && (key(d - 2, "files") || key(d - 2, "children"));
  if (item || (one && d == 0)) {
    scope = d;
    f = FileInfo();
    machine = local = false;
  }
}

void FileScan::objEnd() {
  if (scope < 0 || depth - 1 != scope) return;
  scope = -1;
  if (!machine || !local || f.path.empty()) return;
  if (f.lastDate > last.lastDate) last = f;
  if (files.size() < KEEP) { files.push_back(FileRec(f)); return; }
  auto old = std::min_element(files.begin(), files.end(),
                              [](const FileRec &a, const FileRec &b) { return a.date < b.date; });
  if (old->date < f.date) *old = FileRec(f);
}

void FileScan::value(const char *v, bool isString) {
  if (scope < 0) return;
  if (in("path")) { if (strlen(v) < 199) f.path = v; }
  else if (in("type")) machine = !strcmp(v, "machinecode");
  else if (in("origin")) local = !strcmp(v, "local");
  else if (in("date")) f.date = strtoul(v, nullptr, 10);
  else if (in("thumbnail")) f.thumb = isString && *v;
  else if (in("gcodeAnalysis", "estimatedPrintTime")) f.estSec = atof(v);
  else if (depth == scope + 4 && key(scope, "gcodeAnalysis") && key(scope + 1, "filament") && key(scope + 3, "length"))
    f.filamentMm = (f.filamentMm < 0 ? 0 : f.filamentMm) + (int32_t)atof(v);  // all tools together
  else if (in("prints", "last", "date")) f.lastDate = atof(v);
  else if (in("prints", "last", "printTime")) f.lastSec = atof(v);
  else if (in("prints", "last", "success")) f.lastOk = !strcmp(v, "true");
}

void FileScan::finish() {
  std::sort(files.begin(), files.end(), [](const FileRec &a, const FileRec &b) { return a.date > b.date; });
}
