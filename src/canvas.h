// Tiny drawing layer. Draws into one strip of the screen at a time (RGB565),
// so no full frame buffer is needed. Plain C++, also builds on a PC.
#pragma once
#include <stdint.h>

struct Glyph { uint32_t off; uint8_t w, h; int8_t x, y; uint16_t adv; };  // adv: 1/64 px
struct Font { uint8_t px; const uint8_t *bits; const Glyph *glyphs; };    // ASCII 32..126
struct Icon { uint8_t w, h; const uint8_t *bits; };

constexpr uint16_t rgb(uint32_t c) {
  return (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F);
}

float textWidth(const Font &f, const char *s, float spacing = 0);
bool hasAmPm(const char *s);  // "9:05 PM"
float timeWidth(const Font &f, const Font &small, const char *s, float spacing = 0);

class Canvas {
 public:
  Canvas(uint16_t *buf, int width, int stripHeight) : b(buf), w(width), h(stripHeight) {}
  void strip(int top) { oy = top; }  // which part of the screen the buffer holds

  void clear();
  void fill(int x, int y, int fw, int fh, uint16_t c);
  // Rounded box with a 1 px border.
  void box(int x, int y, int bw, int bh, int r, uint16_t border, uint16_t bg, bool dashed = false);
  // y = top of the CSS text box, x may be a fraction. Returns the end x.
  float text(float x, float y, const char *s, const Font &f, uint16_t c, float spacing = 0);
  float textRight(float x, float y, const char *s, const Font &f, uint16_t c, float spacing = 0);
  // Like text, but the AM or PM of a clock time is drawn in the small font.
  float time(float x, float y, const char *s, const Font &f, const Font &small, uint16_t c, float spacing = 0);
  // Cuts long text with "..".
  void textCut(float x, float y, float maxW, const char *s, const Font &f, uint16_t c);
  void icon(int x, int y, const Icon &i, uint16_t c);
  // Square RGB565 picture. alpha 255 = normal, lower = faded into bg.
  void image(int x, int y, int n, const uint16_t *px, int alpha, uint16_t bg);

 private:
  void px(int x, int y, uint16_t c, int alpha);
  void mask(int x, int y, int mw, int mh, const uint8_t *bits, uint16_t c);
  uint16_t *b;
  int w, h, oy = 0;
};
