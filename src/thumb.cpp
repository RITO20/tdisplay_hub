#include "thumb.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <lgfx/utility/lgfx_pngle.h>
#include "canvas.h"

namespace {
struct Job {
  const uint8_t *png; size_t len, pos;
  int x0, y0, x1, y1;                 // object box, x1 and y1 included
  uint16_t *out; int n, w, h, row;
  int bg[3];
  std::vector<uint32_t> sum;          // r, g, b, count for one output row
};

uint32_t readCb(void *u, uint8_t *buf, uint32_t len) {
  Job &j = *(Job *)u;
  len = std::min<size_t>(len, j.len - j.pos);
  if (buf) memcpy(buf, j.png + j.pos, len);
  j.pos += len;
  return len;
}

void findCb(void *u, uint32_t x, uint32_t y, uint_fast8_t, size_t len, const uint8_t *argb) {
  Job &j = *(Job *)u;
  for (size_t i = 0; i < len; i++) {
    if (argb[i * 4] < 16) continue;
    int px = x + i;
    j.x0 = std::min(j.x0, px); j.x1 = std::max(j.x1, px);
    j.y0 = std::min<int>(j.y0, y); j.y1 = std::max<int>(j.y1, y);
  }
}

void flushRow(Job &j) {
  if (j.row < 0) return;
  uint16_t *o = j.out + (j.row + (j.n - j.h) / 2) * j.n + (j.n - j.w) / 2;
  for (int i = 0; i < j.w; i++) {
    uint32_t *s = &j.sum[i * 4];
    if (s[3]) o[i] = rgb((s[0] / s[3]) << 16 | (s[1] / s[3]) << 8 | (s[2] / s[3]));
  }
  std::fill(j.sum.begin(), j.sum.end(), 0);
}

void drawCb(void *u, uint32_t x, uint32_t y, uint_fast8_t, size_t len, const uint8_t *argb) {
  Job &j = *(Job *)u;
  if ((int)y < j.y0 || (int)y > j.y1) return;
  int row = ((int)y - j.y0) * j.h / (j.y1 - j.y0 + 1);
  if (row != j.row) { flushRow(j); j.row = row; }
  for (size_t i = 0; i < len; i++) {
    int px = x + i;
    if (px < j.x0 || px > j.x1) continue;
    uint32_t *s = &j.sum[(px - j.x0) * j.w / (j.x1 - j.x0 + 1) * 4];
    const uint8_t *p = argb + i * 4;
    for (int c = 0; c < 3; c++) s[c] += (p[c + 1] * p[0] + j.bg[c] * (255 - p[0])) / 255;
    s[3]++;
  }
}
}  // namespace

static pngle_t *decoder = nullptr;

bool thumbInit() {
  if (!decoder) decoder = lgfx_pngle_new();
  return decoder != nullptr;
}

bool makeThumb(const uint8_t *png, size_t len, uint16_t *out, int n, uint16_t bg) {
  Job j{};
  j.png = png; j.len = len; j.out = out; j.n = n; j.row = -1;
  j.x0 = j.y0 = 1 << 20;
  j.x1 = j.y1 = -1;
  j.bg[0] = (bg >> 11) << 3; j.bg[1] = (bg >> 5 & 63) << 2; j.bg[2] = (bg & 31) << 3;
  if (!thumbInit()) return false;
  pngle_t *p = decoder;
  bool ok = lgfx_pngle_prepare(p, readCb, &j) >= 0 && !lgfx_pngle_get_ihdr(p)->interlace &&
            lgfx_pngle_get_width(p) <= 1024 && lgfx_pngle_decomp(p, findCb) >= 0 && j.x1 >= 0;
  if (ok) {
    int w = j.x1 - j.x0 + 1, h = j.y1 - j.y0 + 1, big = std::max(w, h);
    j.w = big > n ? std::max(1, w * n / big) : w;  // only shrinks, never blows up
    j.h = big > n ? std::max(1, h * n / big) : h;
    j.sum.assign(j.w * 4, 0);
    j.pos = 0;
    std::fill(out, out + n * n, bg);
    ok = lgfx_pngle_prepare(p, readCb, &j) >= 0 && lgfx_pngle_decomp(p, drawCb) >= 0;
    flushRow(j);
  }
  return ok;
}

void GcodeThumb::base64(const char *s) {
  for (; *s; s++) {
    char c = *s;
    int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
          : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (v < 0) continue;
    bits = bits << 6 | v;
    nbits += 6;
    if (nbits >= 8) { nbits -= 8; cur.push_back(bits >> nbits & 255); }
  }
}

void GcodeThumb::line() {
  const char *s = l.c_str();
  int w, h, len;
  if (sscanf(s, "; thumbnail begin %dx%d %d", &w, &h, &len) == 3) {
    in = w > 0 && h > 0 && w <= 1024 && h <= 1024 && w * h > bestArea && len > 0 && len <= 40000;
    cur.clear();
    if (in) cur.reserve(len * 3 / 4 + 3);
    area = w * h;
    nbits = after = 0;
  } else if (!strncmp(s, "; thumbnail end", 15)) {
    if (in) { png.swap(cur); bestArea = area; }
    in = false;
    after = 1;
  } else if (in) {
    base64(s[0] == ';' ? s + 1 : s);
    if (cur.size() > 30010) in = false;
  } else if (after && ++after > 20) {
    stop = true;  // pictures stand together, nothing more comes
  }
}

bool GcodeThumb::feed(const uint8_t *p, size_t n) {
  total += n;
  for (; n && !stop; n--, p++) {
    if (*p == '\n') { line(); l.clear(); }
    else if (*p != '\r' && l.size() < 200) l += (char)*p;
  }
  return !stop && total < 65536;
}
