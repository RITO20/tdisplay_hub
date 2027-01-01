#include "canvas.h"
#include <math.h>
#include <string.h>

static uint16_t mix(uint16_t bg, uint16_t fg, int a) {
  int r = (bg >> 11) + (((fg >> 11) - (bg >> 11)) * a + 127) / 255;
  int g = (bg >> 5 & 63) + (((fg >> 5 & 63) - (bg >> 5 & 63)) * a + 127) / 255;
  int u = (bg & 31) + (((fg & 31) - (bg & 31)) * a + 127) / 255;
  return r << 11 | g << 5 | u;
}

static const Glyph &glyph(const Font &f, char ch) {
  return f.glyphs[(ch < 32 || ch > 126 ? '?' : ch) - 32];
}

float textWidth(const Font &f, const char *s, float spacing) {
  float t = 0;
  for (; *s; s++) t += glyph(f, *s).adv / 64.0f + spacing;
  return t;
}

bool hasAmPm(const char *s) {
  size_t n = strlen(s);
  return n > 3 && s[n - 3] == ' ' && (s[n - 2] == 'A' || s[n - 2] == 'P') && s[n - 1] == 'M';
}

static const float AMPM_GAP = 2;

static void digits(char *out, size_t size, const char *s) {  // "9:05 PM" -> "9:05"
  size_t n = strlen(s) - 3;
  if (n >= size) n = size - 1;
  memcpy(out, s, n);
  out[n] = 0;
}

float timeWidth(const Font &f, const Font &small, const char *s, float spacing) {
  if (!hasAmPm(s)) return textWidth(f, s, spacing);
  char t[24];
  digits(t, sizeof t, s);
  return textWidth(f, t, spacing) + AMPM_GAP + textWidth(small, s + strlen(s) - 2);
}

void Canvas::clear() { memset(b, 0, w * h * 2); }

void Canvas::px(int x, int y, uint16_t c, int a) {
  y -= oy;
  if (x < 0 || x >= w || y < 0 || y >= h || a <= 0) return;
  uint16_t &p = b[y * w + x];
  p = a >= 255 ? c : mix(p, c, a);
}

void Canvas::fill(int x, int y, int fw, int fh, uint16_t c) {
  int x1 = x + fw > w ? w : x + fw, y0 = y - oy, y1 = y0 + fh;
  if (x < 0) x = 0;
  if (y0 < 0) y0 = 0;
  if (y1 > h) y1 = h;
  for (int j = y0; j < y1; j++)
    for (int i = x; i < x1; i++) b[j * w + i] = c;
}

void Canvas::box(int x, int y, int bw, int bh, int r, uint16_t border, uint16_t bg, bool dashed) {
  if (y >= oy + h || y + bh <= oy) return;
  fill(x + r, y + 1, bw - 2 * r, bh - 2, bg);
  fill(x + 1, y + r, r, bh - 2 * r, bg);
  fill(x + bw - 1 - r, y + r, r, bh - 2 * r, bg);
  auto on = [&](int i) { return !dashed || i % 5 < 3; };
  for (int i = r; i < bw - r; i++)
    if (on(i)) { px(x + i, y, border, 255); px(x + i, y + bh - 1, border, 255); }
  for (int i = r; i < bh - r; i++)
    if (on(i)) { px(x, y + i, border, 255); px(x + bw - 1, y + i, border, 255); }
  for (int j = 0; j < r; j++) {
    for (int i = 0; i < r; i++) {
      float d = hypotf(r - i - 0.5f, r - j - 0.5f);
      auto cover = [&](float rad) {
        float a = rad - d + 0.5f;
        return (int)(255 * (a < 0 ? 0 : a > 1 ? 1 : a));
      };
      int out = cover(r), in = cover(r - 1);
      int xs[] = {x + i, x + bw - 1 - i}, ys[] = {y + j, y + bh - 1 - j};
      for (int cx : xs) for (int cy : ys) { px(cx, cy, border, out); px(cx, cy, bg, in); }
    }
  }
}

void Canvas::mask(int x, int y, int mw, int mh, const uint8_t *bits, uint16_t c) {
  for (int j = 0; j < mh; j++) {
    if (y + j < oy || y + j >= oy + h) continue;
    for (int i = 0; i < mw; i++) {
      int n = j * mw + i;
      px(x + i, y + j, c, (n & 1 ? bits[n >> 1] & 15 : bits[n >> 1] >> 4) * 17);
    }
  }
}

float Canvas::text(float x, float y, const char *s, const Font &f, uint16_t c, float spacing) {
  int base = (int)floorf(y + f.px * 1.069f + 0.5f);  // Noto ascent
  for (; *s; s++) {
    const Glyph &g = glyph(f, *s);
    if (g.w) mask((int)floorf(x + 0.5f) + g.x, base + g.y, g.w, g.h, f.bits + g.off, c);
    x += g.adv / 64.0f + spacing;
  }
  return x;
}

float Canvas::time(float x, float y, const char *s, const Font &f, const Font &small, uint16_t c, float spacing) {
  if (!hasAmPm(s)) return text(x, y, s, f, c, spacing);
  char t[24];
  digits(t, sizeof t, s);
  x = text(x, y, t, f, c, spacing) + AMPM_GAP;
  return text(x, y + (f.px - small.px) * 1.069f, s + strlen(s) - 2, small, c);  // same baseline
}

float Canvas::textRight(float x, float y, const char *s, const Font &f, uint16_t c, float sp) {
  return text(x - textWidth(f, s, sp), y, s, f, c, sp);
}

void Canvas::textCut(float x, float y, float maxW, const char *s, const Font &f, uint16_t c) {
  if (textWidth(f, s) <= maxW) { text(x, y, s, f, c); return; }
  char t[64];
  strncpy(t, s, sizeof t - 3);
  t[sizeof t - 3] = 0;
  for (int n = strlen(t); n >= 0; n--) {
    strcpy(t + n, "..");
    if (textWidth(f, t) <= maxW) break;
  }
  text(x, y, t, f, c);
}

void Canvas::icon(int x, int y, const Icon &i, uint16_t c) { mask(x, y, i.w, i.h, i.bits, c); }

void Canvas::image(int x, int y, int n, const uint16_t *p, int alpha, uint16_t bg) {
  for (int j = 0; j < n; j++) {
    if (y + j < oy || y + j >= oy + h) continue;
    for (int i = 0; i < n; i++) px(x + i, y + j, mix(bg, p[j * n + i], alpha), 255);
  }
}
