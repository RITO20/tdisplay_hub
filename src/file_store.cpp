#include "file_store.h"
#include <algorithm>
#include <string.h>

static uint32_t hash(const void *p, size_t n, uint32_t h = 2166136261u) {
  for (const uint8_t *b = (const uint8_t *)p; n--; b++) h = (h ^ *b) * 16777619u;
  return h;
}

static bool put(FILE *f, const void *p, size_t n) { return fwrite(p, 1, n, f) == n; }
static bool take(FILE *f, void *p, size_t n) { return fread(p, 1, n, f) == n; }

// ---- list: records, then the sorted index, then one Tail ----

bool FileStore::begin(const std::string &d) {
  dir = d;
  for (int i = 0; i < PICS; i++) {
    FILE *f = fopen(picFile(i).c_str(), "rb");
    if (!f) continue;
    if (!take(f, &key[i], 4)) key[i] = 0;
    fclose(f);
  }
  if (load()) return true;
  index.clear();
  last = FileInfo();
  return false;
}

bool FileStore::load() {
  FILE *f = fopen(file("list").c_str(), "rb");
  if (!f) return false;
  Tail t;
  bool ok = !fseek(f, -(long)sizeof t, SEEK_END) && take(f, &t, sizeof t) && t.magic == MAGIC && t.count <= KEEP;
  long at = ok ? ftell(f) - (long)sizeof t - (long)(t.count * sizeof(Ent)) : -1;
  ok = ok && at >= 0 && !fseek(f, at, SEEK_SET);
  if (ok) {
    index.resize(t.count);
    ok = !t.count || take(f, index.data(), t.count * sizeof(Ent));
    t.path[sizeof t.path - 1] = 0;
    last = FileInfo();
    last.path = t.path;
    last.date = t.rec.date; last.estSec = t.rec.estSec; last.filamentMm = t.rec.filamentMm; last.thumb = t.rec.thumb;
    last.lastDate = t.lastDate; last.lastSec = t.lastSec; last.lastOk = t.lastOk;
  }
  fclose(f);
  return ok;
}

bool FileStore::get(size_t n, FileInfo &o) const {
  o = FileInfo();
  if (n >= index.size()) return false;
  FILE *f = fopen(file("list").c_str(), "rb");
  if (!f) return false;
  Rec r;
  char p[256];
  bool ok = !fseek(f, index[n].off, SEEK_SET) && take(f, &r, sizeof r) && take(f, p, r.len);
  fclose(f);
  if (!ok) return false;
  o.path.assign(p, r.len);
  o.date = r.date; o.estSec = r.estSec; o.filamentMm = r.filamentMm; o.thumb = r.thumb;
  return true;
}

bool FileStore::start() {
  if (out) fclose(out);
  fresh.clear();
  fresh.reserve(KEEP);
  off = 0;
  out = fopen(file("list.new").c_str(), "wb");
  bad = !out;
  return !bad;
}

static void fill(const FileInfo &f, uint32_t &date, int32_t &est, int32_t &mm, uint8_t &thumb, uint8_t &len) {
  date = f.date; est = f.estSec; mm = f.filamentMm; thumb = f.thumb; len = f.path.size();
}

void FileStore::add(const FileInfo &f) {
  if (bad || f.path.size() > 199) return;
  size_t slot = fresh.size();
  if (slot >= KEEP) {  // full: the oldest one has to go
    slot = std::min_element(fresh.begin(), fresh.end(), [](const Ent &a, const Ent &b) { return a.date < b.date; }) - fresh.begin();
    if (fresh[slot].date >= f.date) return;
  }
  Rec r;
  memset(&r, 0, sizeof r);  // also the gaps, they are part of the sum
  fill(f, r.date, r.estSec, r.filamentMm, r.thumb, r.len);
  if (!put(out, &r, sizeof r) || !put(out, f.path.data(), r.len)) { bad = true; return; }
  Ent e = {f.date, off, hash(f.path.data(), r.len, hash(&r, sizeof r))};
  off += sizeof r + r.len;
  if (slot == fresh.size()) fresh.push_back(e);
  else fresh[slot] = e;
}

bool FileStore::finish(const FileInfo &l) {
  if (!out) return false;
  std::sort(fresh.begin(), fresh.end(), [](const Ent &a, const Ent &b) { return a.date != b.date ? a.date > b.date : a.sum > b.sum; });
  freshLast = l;
  Tail t;
  memset(&t, 0, sizeof t);
  fill(l, t.rec.date, t.rec.estSec, t.rec.filamentMm, t.rec.thumb, t.rec.len);
  t.lastDate = l.lastDate; t.lastSec = l.lastSec; t.lastOk = l.lastOk;
  strncpy(t.path, l.path.c_str(), sizeof t.path - 1);
  t.count = fresh.size();
  t.magic = MAGIC;
  bool ok = !bad && (fresh.empty() || put(out, fresh.data(), fresh.size() * sizeof(Ent))) && put(out, &t, sizeof t);
  ok = !fclose(out) && ok;  // a full flash can show up only here
  out = nullptr;
  bad = !ok;
  return ok;
}

bool FileStore::commit() {
  if (bad) return false;
  bool same = fresh.size() == index.size() && std::equal(fresh.begin(), fresh.end(), index.begin(),
                                                          [](const Ent &a, const Ent &b) { return a.sum == b.sum; });
  if (rename(file("list.new").c_str(), file("list").c_str())) return false;  // the old list stays valid
  index.swap(fresh);
  std::vector<Ent>().swap(fresh);
  last = freshLast;
  return !same;
}

// ---- pictures: one small file each ----

std::string FileStore::picFile(int i) const { return file("pic") + std::to_string(i); }

uint32_t FileStore::picKey(const FileInfo &f) {
  uint32_t k = hash(f.path.data(), f.path.size(), hash(&f.date, 4));
  return k ? k : 1;  // 0 = empty
}

bool FileStore::getPic(const FileInfo &f, uint16_t *buf) {
  uint32_t k = picKey(f), got = 0;
  for (int i = 0; i < PICS; i++) {
    if (key[i] != k) continue;
    FILE *in = fopen(picFile(i).c_str(), "rb");
    bool ok = in && take(in, &got, 4) && got == k && take(in, buf, PIC_BYTES);
    if (in) fclose(in);
    if (ok) used[i] = ++clock;
    else key[i] = 0;
    return ok;
  }
  return false;
}

void FileStore::putPic(const FileInfo &f, const uint16_t *buf) {
  int i = std::min_element(used, used + PICS) - used;
  key[i] = 0;
  FILE *o = fopen(picFile(i).c_str(), "wb");
  if (!o) return;
  uint32_t k = picKey(f);
  bool ok = put(o, &k, 4) && put(o, buf, PIC_BYTES);
  ok = !fclose(o) && ok;
  if (ok) key[i] = k;
  used[i] = ++clock;
}
