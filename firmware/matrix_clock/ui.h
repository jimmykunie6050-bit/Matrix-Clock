// ui.h - screen layout, fonts and weather icons for the 64x32 matrix clock.
//
// This file is pure C++ (no Arduino or panel library calls). It draws
// through one hook, ui_px(), which the .ino maps to the panel driver.
// That keeps the layout testable on a PC and portable to other panels.
//
// Screen map (64 x 32 pixels, origin top-left):
//   x 0-15,  y 0-15  : weather icon (16x16, animated)
//   x 18-63, y 1-14  : time, big 8x14 digits, centered in that region
//   y 18-22          : "FRI 12/18"  (left)        "28°"   (right)
//   y 25-29          : "SNOW"       (left)        "31/15" (right, hi/lo)
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>

// ---- provided by the sketch (or by the PC preview harness) ----
void ui_px(int x, int y, uint8_t r, uint8_t g, uint8_t b);

struct RGB { uint8_t r, g, b; };

static const RGB C_BLACK  = {0, 0, 0};
static const RGB C_WHITE  = {255, 255, 255};
static const RGB C_GREY   = {120, 120, 130};
static const RGB C_DKGREY = {90, 90, 110};
static const RGB C_YELLOW = {255, 190, 0};
static const RGB C_ORANGE = {255, 110, 0};
static const RGB C_BLUE   = {40, 110, 255};
static const RGB C_CYAN   = {0, 200, 220};
static const RGB C_MOON   = {230, 220, 150};

struct UiState {
  bool timeValid;
  int  hour, minute, second;   // 24 h clock
  int  wday, month, mday;      // wday 0 = Sunday
  bool use12h;
  bool useC;                   // show temperatures in Celsius (data and colors stay in F)
  bool weatherValid;
  int  tempF, hiF, loF;
  int  wmoCode;                // Open-Meteo / WMO weather code
  bool isDay;
  const char* status;          // shown in place of the time before NTP sync
  uint32_t frame;              // increments every redraw, drives animation
};

// ------------------------------------------------------------------
// Primitives (clipped to the panel)
// ------------------------------------------------------------------
static inline void P(int x, int y, RGB c) {
  if (x < 0 || y < 0 || x > 63 || y > 31) return;
  ui_px(x, y, c.r, c.g, c.b);
}
static void rectF(int x, int y, int w, int h, RGB c) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) P(x + i, y + j, c);
}
static void circleF(int cx, int cy, int r, RGB c) {
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++)
      if (dx * dx + dy * dy <= r * r + r) P(cx + dx, cy + dy, c);
}
static void lineH(int x, int y, int w, RGB c) { for (int i = 0; i < w; i++) P(x + i, y, c); }

// ------------------------------------------------------------------
// Big digits: 4x7 source glyphs drawn at 2x -> 8x14 on screen
// Each row is 4 bits, MSB = leftmost column.
// ------------------------------------------------------------------
static const uint8_t BIG[10][7] = {
  {0x6,0x9,0x9,0x9,0x9,0x9,0x6}, // 0
  {0x2,0x6,0x2,0x2,0x2,0x2,0x7}, // 1
  {0x6,0x9,0x1,0x2,0x4,0x8,0xF}, // 2
  {0xE,0x1,0x1,0x6,0x1,0x1,0xE}, // 3
  {0x9,0x9,0x9,0xF,0x1,0x1,0x1}, // 4
  {0xF,0x8,0xE,0x1,0x1,0x9,0x6}, // 5
  {0x6,0x8,0x8,0xE,0x9,0x9,0x6}, // 6
  {0xF,0x1,0x1,0x2,0x2,0x4,0x4}, // 7
  {0x6,0x9,0x9,0x6,0x9,0x9,0x6}, // 8
  {0x6,0x9,0x9,0x7,0x1,0x1,0x6}, // 9
};
static const int BIG_ADV = 10;   // 8 px glyph + 2 px gap
static const int COLON_ADV = 4;  // 2 px colon + 2 px gap

static void bigDigit(int x, int y, int d, RGB c) {
  for (int row = 0; row < 7; row++)
    for (int col = 0; col < 4; col++)
      if (BIG[d][row] & (0x8 >> col)) rectF(x + col * 2, y + row * 2, 2, 2, c);
}

// ------------------------------------------------------------------
// Small font: 3x5 glyphs, 4 px advance. Each row is 3 bits, MSB = left.
// '*' is drawn as a degree symbol.
// ------------------------------------------------------------------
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
  {'*',{2,5,2,0,0}}, {'%',{5,1,2,4,5}}, {' ',{0,0,0,0,0}},
};

static const uint8_t* glyphFor(char ch) {
  if (ch >= 'a' && ch <= 'z') ch -= 32;
  for (size_t i = 0; i < sizeof(SMALL) / sizeof(SMALL[0]); i++)
    if (SMALL[i].ch == ch) return SMALL[i].rows;
  return SMALL[sizeof(SMALL) / sizeof(SMALL[0]) - 1].rows;  // unknown -> space
}
static int textW(const char* s) { int n = (int)strlen(s); return n ? n * 4 - 1 : 0; }
static int text(int x, int y, const char* s, RGB c) {
  for (; *s; s++, x += 4) {
    const uint8_t* g = glyphFor(*s);
    for (int row = 0; row < 5; row++)
      for (int col = 0; col < 3; col++)
        if (g[row] & (0x4 >> col)) P(x + col, y + row, c);
  }
  return x;
}
static void textR(int xRight, int y, const char* s, RGB c) { text(xRight - textW(s) + 1, y, s, c); }

// ------------------------------------------------------------------
// Weather icons (16x16 box at ox,oy)
// ------------------------------------------------------------------
static void cloud(int ox, int oy, RGB c) {     // ~15 x 9, top at oy+1
  circleF(ox + 5, oy + 5, 3, c);
  circleF(ox + 9, oy + 4, 4, c);
  circleF(ox + 12, oy + 6, 2, c);
  rectF(ox + 2, oy + 6, 12, 3, c);
}
static void sun(int cx, int cy, int r, uint32_t f) {
  circleF(cx, cy, r, C_YELLOW);
  // rays: 8 directions, length pulses slowly
  static const int dx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
  static const int dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  int len = ((f / 10) % 2) ? 2 : 1;
  for (int i = 0; i < 8; i++)
    for (int k = 0; k < len; k++)
      P(cx + dx[i] * (r + 2 + k), cy + dy[i] * (r + 2 + k), C_ORANGE);
}
static void moon(int cx, int cy, int r) {
  circleF(cx, cy, r, C_MOON);
  circleF(cx + 3, cy - 2, r - 1, C_BLACK);     // bite out of it = crescent
}

enum Sky { SKY_CLEAR, SKY_PARTLY, SKY_CLOUDY, SKY_FOG, SKY_DRIZZLE,
           SKY_RAIN, SKY_ICE, SKY_SNOW, SKY_STORM };

static Sky skyFromWmo(int c) {
  if (c == 0) return SKY_CLEAR;
  if (c == 1 || c == 2) return SKY_PARTLY;
  if (c == 3) return SKY_CLOUDY;
  if (c == 45 || c == 48) return SKY_FOG;
  if (c >= 51 && c <= 55) return SKY_DRIZZLE;
  if (c == 56 || c == 57 || c == 66 || c == 67) return SKY_ICE;
  if ((c >= 61 && c <= 65) || (c >= 80 && c <= 82)) return SKY_RAIN;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return SKY_SNOW;
  if (c >= 95) return SKY_STORM;
  return SKY_CLOUDY;
}

static const char* skyLabel(int c) {
  switch (skyFromWmo(c)) {
    case SKY_CLEAR:   return "CLEAR";
    case SKY_PARTLY:  return c == 1 ? "FAIR" : "P.CLOUDY";
    case SKY_CLOUDY:  return "CLOUDY";
    case SKY_FOG:     return "FOG";
    case SKY_DRIZZLE: return "DRIZZLE";
    case SKY_ICE:     return "FRZ RAIN";
    case SKY_RAIN:    return (c >= 80) ? "SHOWERS" : "RAIN";
    case SKY_SNOW:    return (c >= 85) ? "FLURRIES" : "SNOW";
    case SKY_STORM:   return "T-STORM";
  }
  return "";
}

static void drawIcon(int ox, int oy, int code, bool day, uint32_t f) {
  Sky s = skyFromWmo(code);
  switch (s) {
    case SKY_CLEAR:
      if (day) sun(ox + 8, oy + 8, 4, f);
      else {
        moon(ox + 7, oy + 8, 5);
        if ((f / 15) % 2) P(ox + 14, oy + 3, C_WHITE); else P(ox + 13, oy + 12, C_WHITE);
      }
      break;
    case SKY_PARTLY:
      if (day) sun(ox + 6, oy + 5, 3, f); else moon(ox + 6, oy + 5, 4);
      cloud(ox + 1, oy + 6, C_WHITE);
      break;
    case SKY_CLOUDY:
      cloud(ox + 2, oy + 1, C_GREY);
      cloud(ox, oy + 5, C_WHITE);
      break;
    case SKY_FOG: {
      int sh = (f / 8) % 3;
      for (int i = 0; i < 4; i++) lineH(ox + ((i + sh) % 3), oy + 3 + i * 3, 13, C_GREY);
      break;
    }
    case SKY_DRIZZLE:
    case SKY_RAIN:
    case SKY_ICE: {
      cloud(ox, oy, C_GREY);
      RGB drop = (s == SKY_ICE) ? C_CYAN : C_BLUE;
      int len = (s == SKY_DRIZZLE) ? 1 : 2;
      for (int i = 0; i < 4; i++) {
        int x = ox + 2 + i * 4;
        int y = oy + 11 + (int)((f / 3 + i * 2) % 5);
        for (int k = 0; k < len; k++) P(x - k, y + k, drop);
      }
      break;
    }
    case SKY_SNOW:
      cloud(ox, oy, C_GREY);
      for (int i = 0; i < 4; i++) {
        int x = ox + 2 + i * 4 + (int)(((f / 6) + i) % 2);
        int y = oy + 11 + (int)((f / 5 + i * 3) % 5);
        P(x, y, C_WHITE);
      }
      break;
    case SKY_STORM: {
      cloud(ox, oy, C_DKGREY);
      bool flash = (f % 40) < 4;
      RGB b = flash ? C_WHITE : C_YELLOW;
      // lightning bolt
      P(ox + 8, oy + 10, b); P(ox + 7, oy + 11, b); P(ox + 6, oy + 12, b);
      P(ox + 7, oy + 12, b); P(ox + 8, oy + 12, b); P(ox + 7, oy + 13, b);
      P(ox + 6, oy + 14, b); P(ox + 5, oy + 15, b);
      break;
    }
  }
}

// ------------------------------------------------------------------
// Whole screen
// ------------------------------------------------------------------
static RGB tempColor(int f) {
  if (f <= 32) return C_CYAN;
  if (f >= 85) return C_ORANGE;
  return C_WHITE;
}

// temperature as displayed (colour thresholds always use the Fahrenheit value)
static int showT(const UiState& s, int f) {
  if (!s.useC) return f;
  float c = (f - 32) * 5.0f / 9.0f;
  return (int)(c < 0 ? c - 0.5f : c + 0.5f);
}

// Status / setup screen: up to three centred lines of small text
static void drawStatus(const char* l1, RGB c1, const char* l2, const char* l3) {
  if (l1) text(32 - textW(l1) / 2, 4, l1, c1);
  if (l2) text(32 - textW(l2) / 2, 13, l2, C_GREY);
  if (l3) text(32 - textW(l3) / 2, 22, l3, C_WHITE);
}

static void drawScreen(const UiState& s) {
  static const char* DOW[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  char buf[24];

  // --- icon ---
  if (s.weatherValid) drawIcon(0, 0, s.wmoCode, s.isDay, s.frame);

  // --- time (or status text before NTP sync) ---
  if (s.timeValid) {
    int h = s.hour;
    if (s.use12h) { h %= 12; if (h == 0) h = 12; }
    int digits[4]; int n = 0;
    if (h >= 10 || !s.use12h) digits[n++] = h / 10;
    digits[n++] = h % 10;
    int width = n * BIG_ADV + COLON_ADV + 2 * BIG_ADV - 2;
    int x = 18 + (46 - width) / 2;
    const int y = 1;
    for (int i = 0; i < n; i++, x += BIG_ADV) bigDigit(x, y, digits[i], C_WHITE);
    if (s.second % 2 == 0) {            // blinking colon
      rectF(x, y + 3, 2, 2, C_WHITE);
      rectF(x, y + 9, 2, 2, C_WHITE);
    }
    x += COLON_ADV;
    bigDigit(x, y, s.minute / 10, C_WHITE); x += BIG_ADV;
    bigDigit(x, y, s.minute % 10, C_WHITE);

    // --- date line ---
    snprintf(buf, sizeof buf, "%s %d/%d", DOW[s.wday % 7], s.month, s.mday);
    text(0, 18, buf, C_CYAN);
  } else {
    const char* msg = s.status ? s.status : "SYNC";
    text(18 + (46 - textW(msg)) / 2, 6, msg, C_GREY);
  }

  // --- weather lines ---
  if (s.weatherValid) {
    snprintf(buf, sizeof buf, "%d*", showT(s, s.tempF));
    textR(63, 18, buf, tempColor(s.tempF));

    // hi/lo, right aligned: hi orange, slash grey, lo blue
    char hi[8], lo[8];
    snprintf(hi, sizeof hi, "%d", showT(s, s.hiF));
    snprintf(lo, sizeof lo, "%d", showT(s, s.loF));
    int w = textW(hi) + 1 + 3 + 1 + textW(lo);
    int x = 64 - w;
    x = text(x, 25, hi, C_ORANGE);
    x = text(x, 25, "/", C_GREY);
    text(x, 25, lo, C_BLUE);

    // condition word, dropped if it would collide with hi/lo
    const char* lbl = skyLabel(s.wmoCode);
    if (textW(lbl) <= 64 - w - 3) text(0, 25, lbl, C_GREY);
  } else if (s.timeValid) {
    text(0, 25, "NO WX", C_DKGREY);
  }
}
