#include "octo_client.h"
#include <ctype.h>
#include <string.h>
#include "thumb.h"

static std::string enc(const std::string &s) {  // URL path, keeps "/"
  static const char *H = "0123456789ABCDEF";
  std::string o;
  for (unsigned char c : s) {
    if (isalnum(c) || strchr("-_.~/", c)) o += c;
    else { o += '%'; o += H[c >> 4]; o += H[c & 15]; }
  }
  return o;
}

static std::string baseName(const std::string &p) { return p.substr(p.rfind('/') + 1); }

void OctoClient::begin(const std::string &dir) {
  if (!thumbInit()) env.log("no memory for the picture decoder");
  pic114.resize(114 * 114);
  pic72.resize(72 * 72);
  for (auto &p : pic40) p.resize(40 * 40);
  picNew.resize(40 * 40);
  if (!store.begin(dir)) return;
  // Show the saved list at once. media() still loads the new one.
  Lock l(m);
  showPage(0);
  if (!store.last.path.empty()) { setLast(store.last); lastSaved = true; }
}

void OctoClient::setLast(const FileInfo &f) {
  lastInfo = f;
  lastPath = f.path;
  fillJob(pub.last, f);
  pub.lastOk = f.lastOk;
  pub.lastSec = f.lastSec;
  lastPicFor.clear();
}

// ---- UI side ----

void OctoClient::send(uint16_t id, OctoCmd c, int arg) {
  Lock l(m);
  if (c == OctoCmd::List) { wantList = true; return; }
  if (c == OctoCmd::Page) {  // no network needed
    showPage(arg);
    pub.ack = id;
    fresh = true;
    return;
  }
  cmd = Cmd();
  cmd.id = id; cmd.cmd = c; cmd.arg = arg; cmd.at = env.ms();
  if (c == OctoCmd::Select) cmd.path = row[arg & 3].path;  // the row that is on the screen
  else if (c == OctoCmd::Reprint) cmd.path = lastPath;
  else cmd.path = jobPath;
  hasCmd = true;
}

bool OctoClient::poll(OctoStatus &out) {
  Lock l(m);
  if (!fresh) return false;
  fresh = false;
  out = pub;
  return true;
}

// ---- control task ----

void OctoClient::control() {
  Cmd c;
  bool go;
  {
    Lock l(m);
    go = hasCmd;
    c = cmd;
    hasCmd = false;
  }
  if (go) {
    // A tap from before a network hang must not start something later.
    if (env.ms() - c.at < STALE_CMD_MS) run(c);
    else env.log("command too old, dropped");
  }
  if (!polled || env.ms() - polledAt >= POLL_MS) refresh();
  env.sleep(20);
}

bool OctoClient::refresh() {
  JobScan s;
  polled = true;
  int code = env.http("GET", "/api/job", nullptr, 4000, [&](const uint8_t *p, size_t n) { s.feed((const char *)p, n); return true; });
  polledAt = env.ms();
  if (code != 200) {
    char t[40];
    snprintf(t, sizeof t, "job status: %d", code);
    env.log(t);
    return false;
  }
  track.update(s.job, env.ms(), env.minutes());
  publishJob();
  return true;
}

void OctoClient::fillJob(OctoJob &j, const FileInfo &f) const {
  j = OctoJob();
  snprintf(j.file, sizeof j.file, "%s", baseName(f.path).c_str());
  snprintf(j.material, sizeof j.material, "%s", materialOf(f.path).c_str());
  if (f.filamentMm >= 0) {
    if (f.filamentMm < 100000) snprintf(j.filament, sizeof j.filament, "%d.%d m", (int)(f.filamentMm / 1000), (int)(f.filamentMm / 100 % 10));
    else snprintf(j.filament, sizeof j.filament, "%d m", (int)(f.filamentMm / 1000));
  }
  j.estSec = f.estSec;
  j.thumbWait = !f.path.empty();  // media() looks for a picture
}

void OctoClient::publishJob() {
  Lock l(m);
  if (track.path != jobPath) {  // details follow from media()
    jobPath = track.path;
    jobInfo = FileInfo();
    jobInfo.path = jobPath;
    for (auto &f : row) if (jobPath == f.path) jobInfo = f;
    fillJob(pub.job, jobInfo);
  }
  pub.heard++;
  pub.state = track.state;
  pub.pct = track.pct;
  pub.leftSec = track.leftSec;
  pub.elapsedSec = track.elapsedSec;
  pub.pausedSec = track.pausedSec;
  pub.endMin = track.endMin;
  if (track.state == OctoState::Loaded) {
    int now = env.minutes();
    pub.endMin = now < 0 || jobInfo.estSec < 0 ? -1 : (now + jobInfo.estSec / 60) % 1440;
  }
  known = true;
  active = track.state == OctoState::Printing || track.state == OctoState::Paused;
  if (track.justEnded) {
    lastInfo = jobInfo;
    lastPath = jobPath;
    fillJob(pub.last, lastInfo);
    pub.lastOk = track.state == OctoState::Done;
    pub.lastSec = track.elapsedSec;
    lastPicFor.clear();
    lastSaved = false;
  }
  fresh = true;
}

void OctoClient::ack(uint16_t id) {
  Lock l(m);
  pub.ack = id;
  fresh = true;
}

int OctoClient::post(const std::string &path, const char *json) {
  return env.http("POST", path, json, 4000, [](const uint8_t *, size_t) { return true; });
}

void OctoClient::run(const Cmd &c) {
  static const char *NAME[] = {"select", "reprint", "start", "pause", "resume", "cancel", "page", "retry", "list"};
  int code = 0;
  std::function<bool()> done = [] { return true; };
  switch (c.cmd) {
    case OctoCmd::Select:
    case OctoCmd::Reprint:
      if (c.path.empty()) break;
      code = post("/api/files/local/" + enc(c.path), "{\"command\":\"select\",\"print\":false}");
      if (code >= 200 && code < 300) track.clearEnded();
      done = [&] { return track.path == c.path && track.state == OctoState::Loaded; };
      break;
    case OctoCmd::Start:
      // Someone else may have picked another file: only start the one on the screen.
      if (!refresh() || c.path.empty() || track.path != c.path || track.state != OctoState::Loaded) {
        env.log("start refused, file changed");
        break;
      }
      code = post("/api/job", "{\"command\":\"start\"}");
      done = [&] { return track.state == OctoState::Printing; };
      break;
    case OctoCmd::Pause:
      code = post("/api/job", "{\"command\":\"pause\",\"action\":\"pause\"}");
      done = [&] { return track.state != OctoState::Printing; };
      break;
    case OctoCmd::Resume:
      code = post("/api/job", "{\"command\":\"pause\",\"action\":\"resume\"}");
      done = [&] { return track.state != OctoState::Paused; };
      break;
    case OctoCmd::Cancel:
      code = post("/api/job", "{\"command\":\"cancel\"}");
      done = [&] { return track.state != OctoState::Printing && track.state != OctoState::Paused; };
      break;
    case OctoCmd::Retry:
      if (refresh() && track.state == OctoState::Offline) {
        code = post("/api/connection", "{\"command\":\"connect\"}");
        done = [&] { return track.state != OctoState::Offline; };
      } else {
        env.reconnect();
        code = 200;
      }
      break;
    default: break;
  }
  char t[48];
  snprintf(t, sizeof t, "command %s: %d", NAME[(int)c.cmd], code);
  env.log(t);
  if (code >= 200 && code < 300) {  // wait until the printer reports the change
    while (true) {
      refresh();
      if (done()) break;
      if (env.ms() - c.at > 4500) return;  // the UI gives up at 5 s
      env.sleep(250);
    }
  }
  ack(c.id);
}

// ---- media task ----

void OctoClient::showPage(int p) {
  int pages = (store.size() + 3) / 4;
  if (p >= pages) p = pages - 1;
  if (p < 0) p = 0;
  pub.pages = pages;
  pub.page = p;
  pub.rows = 0;
  for (int i = 0; i < 4; i++) {
    if (!store.get(p * 4 + i, row[i])) continue;
    fillJob(pub.files[i], row[i]);
    pub.rows++;
  }
  rowsVersion++;
}

bool OctoClient::picture(const FileInfo &f, uint16_t *buf, int n) {
  if (f.path.empty()) return false;
  std::vector<uint8_t> png;
  int code = 0;
  if (f.thumb) {  // extracted by the OctoPrint plugin
    std::string p = f.path;
    size_t dot = p.rfind('.');
    if (dot != std::string::npos) p.resize(dot);
    png.reserve(8192);
    code = env.http("GET", "/plugin/prusaslicerthumbnails/thumbnail/" + enc(p) + ".png", nullptr, 5000,
                    [&](const uint8_t *d, size_t len) {
                      if (png.size() + len > 40000) return false;
                      png.insert(png.end(), d, d + len);
                      return true;
                    });
    if (code != 200) png.clear();
  }
  if (png.empty()) {  // plugin has none: read it from the top of the G-code
    GcodeThumb g;
    code = env.http("GET", "/downloads/files/local/" + enc(f.path), nullptr, 5000,
                    [&](const uint8_t *d, size_t len) { return g.feed(d, len); });
    png.swap(g.png);
  }
  bool ok = !png.empty() && makeThumb(png.data(), png.size(), buf, n, col::tile);
  char t[64];
  snprintf(t, sizeof t, "picture %d: %s, http %d, png %d bytes", n, ok ? "ok" : "FAILED", code, (int)png.size());
  env.log(t);
  return ok;
}

bool OctoClient::loadList() {
  int found = 0;
  FileScan s([&](const FileInfo &f) { store.add(f); found++; });
  listTry = env.ms();
  if (!store.start()) { env.log("can not write the file list"); return false; }
  uint32_t t0 = env.ms();
  int code = env.http("GET", "/api/files?recursive=true", nullptr, 30000,
                      [&](const uint8_t *p, size_t n) { s.feed((const char *)p, n); return true; });
  char t[64];
  snprintf(t, sizeof t, "file list: %d, %d files, %d ms", code, found, (int)(env.ms() - t0));
  env.log(t);
  listTry = env.ms();
  if (code != 200) return false;
  if (!store.finish(s.last)) { env.log("can not write the file list"); return false; }
  Lock l(m);
  bool changed = store.commit();  // same list as before: keep the page and its pictures
  listed = true;
  listAt = env.ms();
  if (changed) showPage(pub.page);
  if ((lastPath.empty() || lastSaved) && !s.last.path.empty()) {
    if (s.last.path != lastPath || s.last.lastDate != lastInfo.lastDate) setLast(s.last);
    lastSaved = false;
  }
  fresh = true;
  return true;
}

void OctoClient::loadJobInfo(const std::string &path) {
  FileInfo f;
  f.path = path;
  FileScan s([&](const FileInfo &x) { f = x; }, true);
  int code = env.http("GET", "/api/files/local/" + enc(path), nullptr, 5000,
                      [&](const uint8_t *p, size_t n) { s.feed((const char *)p, n); return true; });
  if (code != 200) { f = FileInfo(); f.path = path; }
  bool pic = picture(f, pic114.data(), 114);
  Lock l(m);
  infoFor = path;
  infoAt = env.ms();
  if (path != jobPath) return;  // changed in the meantime, next round
  jobInfo = f;
  fillJob(pub.job, f);
  if (pic) pub.job.thumb114 = pic114.data();
  pub.job.thumbWait = false;
  if (lastPath == path) {
    const uint16_t *keep = pub.last.thumb72;
    bool wait = pub.last.thumbWait;
    lastInfo = f;
    fillJob(pub.last, f);
    pub.last.thumb72 = keep;
    pub.last.thumbWait = wait;
  }
  fresh = true;
}

void OctoClient::media() {
  std::string job, last;
  FileInfo li, rows[4];
  bool act, want, haveList, seen;
  int version;
  bool complete;
  {
    Lock l(m);
    seen = known;
    job = jobPath;
    last = lastPath;
    li = lastInfo;
    act = active;
    want = wantList;
    haveList = listed;
    version = rowsVersion;
    complete = jobInfo.estSec >= 0;
    for (int i = 0; i < pub.rows; i++) rows[i] = row[i];
  }
  uint32_t now = env.ms();
  if (!seen) { env.sleep(50); return; }

  // A new upload has no analysis yet: look again now and then.
  if (!job.empty() && (job != infoFor || (!complete && now - infoAt > 60000))) { loadJobInfo(job); return; }
  if (job.empty()) infoFor.clear();

  // The full list costs the Pi seconds of work, so never while printing.
  bool old = want && now - listAt > LIST_AGE_MS;
  if (!act && (!haveList || old) && (!listTry || now - listTry > 15000)) {
    loadList();
    Lock l(m);
    wantList = false;
    return;
  }
  if (want && haveList && !old) { Lock l(m); wantList = false; }

  if (!last.empty() && last != lastPicFor) {
    bool ok = picture(li, pic72.data(), 72);
    Lock l(m);
    lastPicFor = last;
    if (last == lastPath) { pub.last.thumb72 = ok ? pic72.data() : nullptr; pub.last.thumbWait = false; fresh = true; }
    return;
  }

  if (!act && version != rowsDone) {
    for (int i = 0; i < 4; i++) {
      if (rows[i].path.empty()) continue;
      bool ok = store.getPic(rows[i], picNew.data());  // one of the last 5 pages
      if (!ok && (ok = picture(rows[i], picNew.data(), 40))) store.putPic(rows[i], picNew.data());
      Lock l(m);
      if (version != rowsVersion) return;  // page changed, start again
      if (ok) { memcpy(pic40[i].data(), picNew.data(), picNew.size() * 2); pub.files[i].thumb40 = pic40[i].data(); }
      pub.files[i].thumbWait = false;
      fresh = true;
    }
    rowsDone = version;
    return;
  }
  env.sleep(50);
}
