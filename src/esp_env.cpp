#include "esp_env.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <memory>
#include <new>
#include <time.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
extern "C" {
#include <esp_private/wifi.h>
}
#include "config_gen.h"

// Is this address there at all? A refused connection counts as yes.
static const char *reach(IPAddress ip, uint16_t port) {
  WiFiClient c;
  uint32_t t = millis();
  if (c.connect(ip, port, 1000)) return "yes";
  return millis() - t < 900 ? "yes, refused" : "NO";
}

// Hardware address the display has for this IP. False = the other side never
// answered "who has this address", so nothing can be sent to it.
static bool findMac(IPAddress ip, uint8_t out[6]) {
  netif *n = (netif *)esp_netif_get_netif_impl(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"));
  ip4_addr_t a;
  a.addr = (uint32_t)ip;
  eth_addr *mac = nullptr;
  const ip4_addr_t *found;
  LOCK_TCPIP_CORE();
  bool ok = n && etharp_find_addr(n, &a, &mac, &found) >= 0;
  if (ok) memcpy(out, mac->addr, 6);
  UNLOCK_TCPIP_CORE();
  return ok;
}

static String macOf(IPAddress ip) {
  uint8_t m[6];
  char t[20] = "none";
  if (findMac(ip, m)) snprintf(t, sizeof t, "..%02x:%02x:%02x", m[3], m[4], m[5]);
  return t;
}

// The Pi often does not answer the normal "who has this address" broadcast.
// So its hardware address is saved, and the question goes to the Pi directly.
// Its answer fills the address table as usual. If the Pi got a new network
// card, nobody answers and the normal broadcast still follows.
static uint8_t piMac[6];
static bool piKnown = false;

static void loadPiMac() {
  Preferences p;
  p.begin("net", true);
  piKnown = p.getString("ip") == CFG_HOST && p.getBytes("mac", piMac, 6) == 6;
}

static void savePiMac(IPAddress pi) {  // after a good answer
  uint8_t m[6];
  if (!findMac(pi, m) || (piKnown && !memcmp(m, piMac, 6))) return;
  memcpy(piMac, m, 6);
  piKnown = true;
  Preferences p;
  p.begin("net", false);
  p.putString("ip", CFG_HOST);
  p.putBytes("mac", piMac, 6);
  Serial.println("[net] pi address saved");
}

static void askPi(IPAddress pi) {
  uint8_t m[6];
  if (!piKnown || findMac(pi, m)) return;
  uint8_t f[42] = {0};
  uint32_t me = WiFi.localIP(), to = pi;
  memcpy(f, piMac, 6);
  WiFi.macAddress(f + 6);
  static const uint8_t ARP_REQUEST[] = {0x08, 0x06, 0, 1, 0x08, 0, 6, 4, 0, 1};
  memcpy(f + 12, ARP_REQUEST, sizeof ARP_REQUEST);
  memcpy(f + 22, f + 6, 6);
  memcpy(f + 28, &me, 4);
  memcpy(f + 38, &to, 4);
  uint32_t t = millis();
  for (int i = 0; i < 5; i++) {
    esp_wifi_internal_tx(WIFI_IF_STA, f, sizeof f);
    for (int k = 0; k < 15; k++) {
      delay(10);
      if (!findMac(pi, m)) continue;
      Serial.printf("[net] pi answered directly after %u ms\n", (unsigned)(millis() - t));
      return;
    }
  }
}

// Says which part of the way to OctoPrint is broken.
static void diagnose(const char *path, int code, uint32_t took) {
  static uint32_t last = 0;
  if (last && millis() - last < 5000) return;
  last = millis();
  IPAddress pi;
  pi.fromString(CFG_HOST);
  const char *router = reach(WiFi.gatewayIP(), 80), *host = reach(pi, CFG_PORT);
  Serial.printf("[net] %.24s: %d after %u ms, signal %d dBm, channel %d, router %s, pi %s, pi mac %s\n", path, code,
                (unsigned)took, WiFi.RSSI(), WiFi.channel(), router, host, macOf(pi).c_str());
}

void EspEnv::begin() {
  loadPiMac();
  WiFi.onEvent([](WiFiEvent_t e, WiFiEventInfo_t i) {
    if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
      Serial.printf("[net] %lu wifi lost, reason %d\n", millis(), i.wifi_sta_disconnected.reason);
    else if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP)
      Serial.printf("[net] %lu wifi up, signal %d dBm, channel %d, ip %s\n", millis(), WiFi.RSSI(), WiFi.channel(),
                    WiFi.localIP().toString().c_str());
    else if (e == ARDUINO_EVENT_WIFI_STA_LOST_IP)
      Serial.printf("[net] %lu ip lost\n", millis());
  });
  WiFi.persistent(false);  // settings come from config.ini, not from old flash data
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("tdisplay-hub");
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  // Several access points can share one name: look at all, take the strongest.
  // The default joins the first one found, even a weak one.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  WiFi.begin(CFG_SSID, CFG_PASS);
  configTzTime(CFG_TZ, "pool.ntp.org", "time.google.com");
}

uint32_t EspEnv::ms() { return millis(); }
void EspEnv::sleep(uint32_t t) { delay(t); }
void EspEnv::log(const char *s) {
  // Not ESP.getFreeHeap(): it also counts about 42 KB that normal code can not use.
  Serial.printf("[octo] %s (wifi %s, free %u, low %u, block %u)\n", s, WiFi.isConnected() ? "ok" : "down",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}
void EspEnv::reconnect() { if (!WiFi.isConnected()) WiFi.reconnect(); }

WallClock EspEnv::clock() {
  static const char *D[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char *M[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  WallClock c;
  time_t t = time(nullptr);
  if (t < 1700000000) return c;  // no internet time yet
  struct tm b;
  localtime_r(&t, &b);
  c.minutes = b.tm_hour * 60 + b.tm_min;
  snprintf(c.date, sizeof c.date, "%s %d %s", D[b.tm_wday], b.tm_mday, M[b.tm_mon]);
  return c;
}
int EspEnv::minutes() { return clock().minutes; }

static const int BUF = 1024;

int EspEnv::http(const char *method, const std::string &path, const char *json, uint32_t timeoutMs, Sink sink) {
  if (!WiFi.isConnected()) { delay(200); return -100; }
  IPAddress pi;
  bool isIp = pi.fromString(CFG_HOST);
  if (isIp) askPi(pi);
  WiFiClient net;
  HTTPClient h;
  h.setReuse(false);
  h.setConnectTimeout(2000);
  h.setTimeout(timeoutMs);
  if (!h.begin(net, CFG_HOST, CFG_PORT, path.c_str())) return -101;
  h.addHeader("X-Api-Key", CFG_KEY);
  if (json) h.addHeader("Content-Type", "application/json");
  uint32_t t0 = millis();
  int code = h.sendRequest(method, (uint8_t *)json, json ? strlen(json) : 0);
  std::unique_ptr<uint8_t[]> buf(code == 200 ? new (std::nothrow) uint8_t[BUF] : nullptr);
  if (code == 200 && !buf) code = -104;  // no memory right now, the next poll tries again
  if (code == 200) {
    int left = h.getSize();  // -1 = unknown, read until closed
    uint32_t last = millis();
    while (left != 0) {
      int n = net.available();
      if (n > 0) {
        n = net.read(buf.get(), n > BUF ? BUF : n);
        if (n <= 0) break;
        if (!sink(buf.get(), n)) { code = -102; break; }
        if (left > 0) left -= n;
        last = millis();
        // Let the idle task run during long downloads.
        static thread_local uint8_t turn = 0;
        if (++turn == 0) delay(1);
      } else {
        if (!net.connected() && !net.available()) break;
        if (millis() - last > timeoutMs) break;
        delay(1);
      }
    }
    if (left > 0 && code == 200) code = -103;  // cut off
  }
  h.end();
  if (code > 0 && isIp) savePiMac(pi);
  if (code < 0 && code != -102) diagnose(path.c_str(), code, millis() - t0);
  return code;
}
