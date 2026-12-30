// PNG file -> square RGB565 picture. Cuts the empty edge off, fits the object in the middle.
#pragma once
#include <stddef.h>
#include <stdint.h>
// Takes the 44 KB the decoder needs, once and for good. Later there may be
// enough free memory, but not in one piece. Call first thing at start.
bool thumbInit();
// Not for two tasks at once, the decoder is shared.
bool makeThumb(const uint8_t *png, size_t len, uint16_t *out, int n, uint16_t bg);

// Finds the picture a slicer puts at the top of a G-code file
// ("; thumbnail begin 230x110 2172", base64 lines, "; thumbnail end").
#include <string>
#include <vector>
class GcodeThumb {
 public:
  bool feed(const uint8_t *p, size_t n);  // false = no need to read more
  std::vector<uint8_t> png;               // biggest PNG found, or empty
 private:
  void line();
  void base64(const char *s);
  std::vector<uint8_t> cur;
  std::string l;
  size_t total = 0;
  uint32_t bits = 0;
  int nbits = 0, area = 0, bestArea = 0, after = 0;
  bool in = false, stop = false;
};
