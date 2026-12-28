// hub75_pages.h - drawing helpers for the ESPHome sensor matrix (64x32 HUB75).
//
// Same fonts and look as the matrix clock: 3x5 small font for labels,
// 8x14 big digits for the temperature. ESPHome includes this file via
// `esphome: includes:` and the display lambda calls draw_sensor_page().
//
// Page layout (64 x 32):
//   y 1-5   : room label (grey, left)            humidity % (right, colored)
//   y 9-22  : temperature, big digits, centered, colored by threshold
//   y 29    : page dots (current page white)
#pragma once
#include "esphome.h"
#include <cmath>
#include <cstring>
#include <cstdio>

namespace hp {

using esphome::Color;
using esphome::display::Display;

enum Kind { INDOOR = 0, OUTDOOR = 1, POOL = 2 };

static const Color GREY(120, 120, 130), DKGREY(60, 60, 70), WHITE(255, 255, 255),
    CYAN(0, 200, 220), BLUE(40, 110, 255), ORANGE(255, 110, 0), RED(255, 40, 40),
    GREEN(40, 220, 90);

// ---------------- colour rules (edit thresholds here) ----------------
inline Color temp_color(Kind k, float t) {
  switch (k) {
    case INDOOR:  return t < 62 ? BLUE : (t > 76 ? ORANGE : WHITE);
    case OUTDOOR: return t <= 32 ? CYAN : (t >= 85 ? ORANGE : WHITE);
    case POOL:    return t < 78 ? BLUE : (t > 86 ? ORANGE : GREEN);
  }
  return WHITE;
}
inline Color hum_color(Kind k, float h) {
  if (k != INDOOR) return CYAN;                 // outdoor RH swings naturally: no warnings
  return h < 30 ? ORANGE : (h > 60 ? RED : CYAN);
}

// ---------------- primitives ----------------
inline void px(Display &it, int x, int y, Color c) {
  if (x < 0 || y < 0 || x > 63 || y > 31) return;
  it.draw_pixel_at(x, y, c);
}
inline void rect(Display &it, int x, int y, int w, int h, Color c) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(it, x + i, y + j, c);
}

// 4x7 digits drawn 2x -> 8x14
static const uint8_t BIG[10][7] = {
  {0x6,0x9,0x9,0x9,0x9,0x9,0x6}, {0x2,0x6,0x2,0x2,0x2,0x2,0x7},
  {0x6,0x9,0x1,0x2,0x4,0x8,0xF}, {0xE,0x1,0x1,0x6,0x1,0x1,0xE},
  {0x9,0x9,0x9,0xF,0x1,0x1,0x1}, {0xF,0x8,0xE,0x1,0x1,0x9,0x6},
  {0x6,0x8,0x8,0xE,0x9,0x9,0x6}, {0xF,0x1,0x1,0x2,0x2,0x4,0x4},
  {0x6,0x9,0x9,0x6,0x9,0x9,0x6}, {0x6,0x9,0x9,0x7,0x1,0x1,0x6},
};
static const int BIG_ADV = 10;
inline void big_digit(Display &it, int x, int y, int d, Color c) {
  for (int r = 0; r < 7; r++)
    for (int col = 0; col < 4; col++)
      if (BIG[d][r] & (0x8 >> col)) rect(it, x + col * 2, y + r * 2, 2, 2, c);
}

// 3x5 small font, 4 px advance
struct Glyph { char ch; uint8_t rows[5]; };
static const Glyph SMALL[] = {
  {'0',{7,5,5,5,7}}, {'1',{2,6,2,2,7}}, {'2',{7,1,7,4,7}}, {'3',{7,1,3,1,7}},
  {'4',{5,5,7,1,1}}, {'5',{7,4,7,1,7}}, {'6',{7,4,7,5,7}}, {'7',{7,1,1,2,2}},
  {'8',{2,5,2,5,2}}, {'9',{7,5,7,1,7}},
  {'A',{2,5,7,5,5}}, {'B',{6,5,6,5,6}}, {'C',{3,4,4,4,3}}, {'D',{6,5,5,5,6}},
  {'E',{7,4,6,4,7}}, {'F',{7,4,6,4,4}}, {'G',{3,4,5,5,3}}, {'H',{5,5,7,5,5}},
  {'I',{7,2,2,2,7}}, {'J',{1,1,1,5,2}}, {'K',{5,5,6,5,5}}, {'L',{4,4,4,4,7}},
  {'M',{5,7,5,5,5}}, {'N',{6,5,5,5,5}}, {'O',{2,5,5,5,2}}, {'P',{6,5,6,4,4}},
  {'Q',{2,5,5,6,3}}, {'R',{6,5,6,5,5}}, {'S',{3,4,2,1,6}}, {'T',{7,2,2,2,2}},
  {'U',{5,5,5,5,7}}, {'V',{5,5,5,5,2}}, {'W',{5,5,5,7,5}}, {'X',{5,5,2,5,5}},
  {'Y',{5,5,2,2,2}}, {'Z',{7,1,2,4,7}},
  {'/',{1,1,2,4,4}}, {'-',{0,0,7,0,0}}, {':',{0,2,0,2,0}}, {'.',{0,0,0,0,2}},
  {'%',{5,1,2,4,5}}, {' ',{0,0,0,0,0}},
};
inline const uint8_t *glyph(char ch) {
  if (ch >= 'a' && ch <= 'z') ch -= 32;
  for (const auto &g : SMALL) if (g.ch == ch) return g.rows;
  return SMALL[sizeof(SMALL) / sizeof(SMALL[0]) - 1].rows;
}
inline int text_w(const char *s) { int n = (int) strlen(s); return n ? n * 4 - 1 : 0; }
inline void text(Display &it, int x, int y, const char *s, Color c) {
  for (; *s; s++, x += 4) {
    const uint8_t *g = glyph(*s);
    for (int r = 0; r < 5; r++)
      for (int col = 0; col < 3; col++)
        if (g[r] & (0x4 >> col)) px(it, x + col, y + r, c);
  }
}

// big signed temperature with a small degree ring, centred
inline void big_temp(Display &it, float t, Color c) {
  const int y = 9;
  if (std::isnan(t)) {                          // sensor unavailable
    int x = (64 - 18) / 2;
    rect(it, x, y + 6, 8, 2, DKGREY); rect(it, x + 10, y + 6, 8, 2, DKGREY);
    return;
  }
  int v = (int) lroundf(t);
  bool neg = v < 0;
  char s[12];
  snprintf(s, sizeof s, "%d", neg ? -v : v);
  int n = (int) strlen(s);
  int w = n * BIG_ADV - 2 + (neg ? 8 : 0) + 5;
  int x = (64 - w) / 2;
  if (neg) { rect(it, x, y + 6, 6, 2, c); x += 8; }
  for (int i = 0; i < n; i++, x += BIG_ADV) big_digit(it, x, y, s[i] - '0', c);
  px(it, x + 1, y, c); px(it, x, y + 1, c); px(it, x + 2, y + 1, c); px(it, x + 1, y + 2, c);
}

// one full page
inline void draw_sensor_page(Display &it, const char *label, float t, float h, Kind k,
                             int page, int pages) {
  text(it, 0, 1, label, GREY);
  if (!std::isnan(h)) {
    char b[16];
    snprintf(b, sizeof b, "%d%%", (int) lroundf(h));
    text(it, 64 - text_w(b), 1, b, hum_color(k, h));
  }
  big_temp(it, t, std::isnan(t) ? DKGREY : temp_color(k, t));
  int x0 = 32 - pages * 2 + 1;
  for (int d = 0; d < pages; d++) {
    int x = x0 + d * 4;
    px(it, x, 29, d == page ? WHITE : DKGREY);
    if (d == page) px(it, x + 1, 29, WHITE);
  }
}

}  // namespace hp
