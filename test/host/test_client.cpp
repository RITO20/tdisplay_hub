// Runs the real OctoPrint link and UI against a pretend OctoPrint, with fake time.
// Run: test/host/run.sh
#include <map>
#include <string>
#include "../../src/hub.h"
#include "../../src/octo_client.h"

static int fails = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL client line %d: %s\n", __LINE__, #x); } } while (0)

struct Mock : Env {
  uint32_t t = 1000;
  std::string state = "Printing", file = "sub/clip_PETG_1h.gcode";
  float pct = 50; int time = 1800, left = 1800, reply = 204, listCalls = 0, stoppedAt = 0;
  bool up = true, frozen = false;
  std::string posts, thumbs, lastLog;
  std::string str(const char *p) { return std::string(p); }
  std::string entry(const char *path, int date, int est, const char *more = "") {
    char b[700];
    snprintf(b, sizeof b, "{\"dashboard\":{\"path\":\"wrong\",\"x\":\"[1, {2}]\"},\"date\":%d,\"gcodeAnalysis\":{\"progress\":[[0,1.5],[0.5,{\"a\":[]}]],"
             "\"estimatedPrintTime\":%d.4,\"filament\":{\"tool0\":{\"length\":3210.7,\"volume\":1}}},\"origin\":\"local\",\"path\":\"%s\","
             "\"thumbnail\":\"plugin/x.png\",\"type\":\"machinecode\"%s}", date, est, path, more);
    return b;
  }
  int http(const char *method, const std::string &path, const char *json, uint32_t, Sink sink) override {
    t += 50;
    if (!up) { t += 1000; return -1; }
    std::string out;
    if (std::string(method) == "POST") {
      posts += path + " " + json + "\n";
      if (reply >= 300 || frozen) return reply;
      std::string j = json;
      if (j.find("\"select\"") != std::string::npos) { file = path.substr(17); size_t s; while ((s = file.find("%20")) != std::string::npos) file.replace(s, 3, " "); pct = 0; time = left = -1; state = "Operational"; }
      else if (j.find("\"start\"") != std::string::npos) { state = "Printing"; time = 0; left = 3600; }
      else if (j.find("\"resume\"") != std::string::npos) state = "Printing";
      else if (j.find("\"action\":\"pause\"") != std::string::npos) state = "Paused";
      else if (j.find("\"cancel\"") != std::string::npos) { state = "Operational"; pct = 0; }
      else if (j.find("\"connect\"") != std::string::npos) state = "Operational";
      return reply;
    }
    if (path == "/api/job") {
      auto n = [](float v) { return v < 0 ? std::string("null") : std::to_string(v); };
      out = "{\"error\":null,\"job\":{\"file\":{\"path\":" + (file.empty() ? "null" : "\"" + file + "\"") + "},\"filament\":null},\"progress\":{\"completion\":" +
            n(pct) + ",\"printTime\":" + n(time) + ",\"printTimeLeft\":" + n(left) + "},\"state\":\"" + state + "\"}";
    } else if (path.find("/api/files/local/") == 0) {
      out = entry(path.substr(17).c_str(), 5, 3600);
    } else if (path.find("/api/files") == 0) {
      listCalls++; t += 4000;
      out = "{\"files\":[" + entry("old.gcode", 10, 600) + "," + entry("new file_PLA.gcode", 99, 45240, ",\"prints\":{\"last\":{\"date\":500.0,\"success\":false,\"printTime\":70.2}}") +
            ",{\"type\":\"folder\",\"origin\":\"local\",\"path\":\"sub\",\"children\":[" + entry("sub/clip_PETG_1h.gcode", 50, 3600) + "],\"date\":9999}"
            ",{\"origin\":\"printer\",\"path\":\"SD.GCO\",\"type\":\"machinecode\",\"date\":999}" + "," + entry("a\\u00e9\\\"b.gcode", 40, 60) +
            "," + entry("p2_TPU.gcode", 5, 60) + "],\"free\":1}";
    } else if (path.find("/downloads/files/local/new%20file_PLA.gcode") == 0) {  // picture only in the G-code
      out = "; HEADER_BLOCK_START\r\n; thumbnail begin 2x2 4\n; AAAA\n; thumbnail end\n;\n; thumbnail begin 8x4 112\n; iVBORw0KGgoAAAANSUhEUgAAAAgAAAAECAYAAACz\n; zX7wAAAAG0lEQVR4nGNgIBb8Z2D4/5+B4T+6OBPR\n; JuACAFm9A//3pnVbAAAAAElFTkSuQmCC\n; thumbnail end\n";
      for (int i = 0; i < 9000; i++) out += "G1 X1 Y1\n";
    } else {
      thumbs += path + "\n";
      return 404;
    }
    for (size_t i = 0; i < out.size(); i += 7) if (!sink((const uint8_t *)out.data() + i, std::min<size_t>(7, out.size() - i))) { stoppedAt = i; return -2; }
    return 200;
  }
  uint32_t ms() override { return t; }
  void sleep(uint32_t n) override { t += n; }
  int minutes() override { return 600; }
  void log(const char *l) override { lastLog = l; }
};

struct Rig {
  Mock net; OctoClient link{net}; OctoPrint octo{link}; Hub hub{octo}; OctoStatus st;
  void ui() { hub.clock.minutes = 600; if (link.poll(st)) octo.onStatus(st, net.t, hub.clock); hub.tick(net.t); }
  void run(uint32_t ms) { for (uint32_t e = net.t + ms; (int32_t)(e - net.t) > 0;) { link.control(); ui(); link.media(); ui(); } }
  void press(int x, int y) { ui(); for (int i = 0; i < 4; i++) hub.touch(true, x, y, net.t); for (int i = 0; i < 5; i++) hub.touch(false, 0, 0, net.t); }
  void tap(int x, int y, int wait = 3000) { press(x, y); run(wait); }
  OctoScreen at() { return octo.screen(); }
  bool posted(const char *s) { bool r = net.posts == s; if (!r) printf("posts were:\n%s", net.posts.c_str()); net.posts.clear(); return r; }
  Rig() { link.begin(); run(3000); press(120, 170); run(3000); }
};
static const int L = 60, R = 180, B = 290;

int main() {
  CHECK(materialOf("a_PLA_0.2.gcode") == "PLA"); CHECK(materialOf("spare_plate.gcode") == "--"); CHECK(materialOf("x-petg2.gcode") == "PETG");
  {
    Rig r;
    CHECK(r.at() == OctoScreen::Print && r.st.pct == 50 && r.st.endMin == 630);
    CHECK(std::string(r.st.job.file) == "clip_PETG_1h.gcode" && std::string(r.st.job.material) == "PETG");
    CHECK(std::string(r.st.job.filament) == "3.2 m" && r.st.job.estSec == 3600);
    r.run(120000); CHECK(r.net.listCalls == 0);                       // never loads the big list while printing
    r.tap(L, B); CHECK(r.at() == OctoScreen::Pause && r.posted("/api/job {\"command\":\"pause\",\"action\":\"pause\"}\n"));
    r.run(60000); CHECK(r.st.pausedSec >= 58 && r.st.pausedSec <= 66);
    r.tap(L, B); CHECK(r.at() == OctoScreen::Print && r.posted("/api/job {\"command\":\"pause\",\"action\":\"resume\"}\n"));
    r.tap(R, B); CHECK(r.at() == OctoScreen::Confirm && r.posted(""));
    r.tap(R, B); CHECK(r.at() == OctoScreen::Cancel && r.posted("/api/job {\"command\":\"cancel\"}\n"));
    CHECK(r.st.pct == 50 && r.st.elapsedSec == 1800 && r.st.endMin == 600 && !r.st.lastOk);
    r.run(10000); CHECK(r.at() == OctoScreen::Cancel && r.net.listCalls == 1);  // now the list
    CHECK(r.st.rows == 4 && r.st.pages == 2);                         // SD card file is left out
    CHECK(std::string(r.st.files[0].file) == "new file_PLA.gcode" && std::string(r.st.files[1].file) == "clip_PETG_1h.gcode");
    CHECK(std::string(r.st.files[2].file) == "a\xC3\xA9\"b.gcode" && std::string(r.st.files[3].file) == "old.gcode");
    CHECK(r.net.thumbs.find("/new%20file_PLA.png") != std::string::npos);
    const uint16_t *pic = r.st.files[0].thumb40;                      // 2x2 red square in the middle
    CHECK(pic && pic[19 * 40 + 19] == 0xF800 && pic[20 * 40 + 20] == 0xF800 && pic[18 * 40 + 19] == col::tile);
    CHECK(!r.st.files[0].thumbWait && !r.st.files[1].thumbWait && !r.st.job.thumbWait);
    CHECK(!r.st.files[1].thumb40 && r.net.stoppedAt > 0 && r.net.stoppedAt < 1000);  // stops reading early
    r.tap(L, B); CHECK(r.at() == OctoScreen::Idle);
    r.tap(R, B); CHECK(r.at() == OctoScreen::Loaded && r.posted("/api/files/local/sub/clip_PETG_1h.gcode {\"command\":\"select\",\"print\":false}\n"));
    r.tap(L, B); CHECK(r.at() == OctoScreen::Files);
    r.tap(120, 60); CHECK(r.at() == OctoScreen::Loaded && r.posted("/api/files/local/new%20file_PLA.gcode {\"command\":\"select\",\"print\":false}\n"));
    CHECK(r.st.job.estSec == 45240 || r.st.job.estSec == 3600);
    r.press(R, B); r.net.file = "other.gcode"; r.run(3000);           // somebody else picked another file
    CHECK(r.posted("") && r.at() == OctoScreen::Loaded && std::string(r.st.job.file) == "other.gcode");
    r.tap(R, B); CHECK(r.at() == OctoScreen::Print && r.posted("/api/job {\"command\":\"start\"}\n"));
    r.net.state = "Finishing"; r.net.pct = 100; r.net.time = 3700; r.run(3000); CHECK(r.at() == OctoScreen::Print && r.st.pct == 99);
    r.net.state = "Operational"; r.net.left = 0; r.run(3000);
    CHECK(r.at() == OctoScreen::Done && r.st.elapsedSec == 3700 && r.st.lastOk && std::string(r.st.last.file) == "other.gcode");
    r.run(5000); CHECK(r.at() == OctoScreen::Done);
    r.tap(L, B); r.tap(L, B); r.press(200, B); r.ui(); CHECK(r.st.files[0].thumbWait); r.run(3000); CHECK(r.st.page == 1 && r.st.rows == 1 && !r.st.files[0].thumbWait);
    r.tap(120, 200); CHECK(r.posted("") && r.at() == OctoScreen::Files);  // empty row
  }
  {
    Rig r;                                                            // printer refuses
    r.net.reply = 409; r.tap(L, B, 500); CHECK(r.at() == OctoScreen::Print && !r.octo.busy());
    r.net.reply = 204; r.net.frozen = true; r.net.posts.clear();      // accepted, nothing happens
    r.press(L, B); r.press(L, B); r.run(6000); CHECK(!r.octo.busy() && r.at() == OctoScreen::Print);
    CHECK(r.posted("/api/job {\"command\":\"pause\",\"action\":\"pause\"}\n"));  // one tap, one command
    r.net.frozen = false;
    r.press(L, B); r.net.t += 4000; r.run(3000); CHECK(r.posted("") && r.at() == OctoScreen::Print);  // too old, dropped
    r.net.up = false; r.run(8000); CHECK(r.at() == OctoScreen::Print); r.run(6000); CHECK(r.at() == OctoScreen::NoHost);
    r.tap(120, B); CHECK(r.at() == OctoScreen::NoHost && r.posted(""));
    r.net.up = true; r.run(4000); CHECK(r.at() == OctoScreen::Print);
    r.net.state = "Offline after error"; r.run(3000); CHECK(r.at() == OctoScreen::NoHost && r.posted(""));  // never connects by itself
    r.net.file = ""; r.tap(120, B); CHECK(r.at() == OctoScreen::Idle && r.posted("/api/connection {\"command\":\"connect\"}\n"));
  }
  {
    Rig r; r.net.state = "Cancelling"; r.run(3000); CHECK(r.at() == OctoScreen::Cancel);  // stopped from the web page
    r.net.state = "Operational"; r.net.pct = 100; r.run(3000); CHECK(r.at() == OctoScreen::Cancel);
  }
  printf("client: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
