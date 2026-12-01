#pragma once
// FieldMesh UI: 1-bit frame buffer in device pixels.
//
// Layout = Adafruit GFX drawBitmap()/DisplayDriver::drawXbm() format: rows from top to bottom,
// stride = ceil(width/8) bytes, MSB = left pixel. A finished frame can therefore be handed to any
// driver in one call. Header-only, no Arduino dependency (unit tested on the host).

#include <stdint.h>
#include <string.h>
#include "FmFont.h"

class FmCanvas {
  uint8_t* _buf;
  int _w, _h, _stride;

public:
  FmCanvas(uint8_t* buf, int w, int h) : _buf(buf), _w(w), _h(h), _stride((w + 7) / 8) {}

  static int bufferSize(int w, int h) { return ((w + 7) / 8) * h; }

  int width() const { return _w; }
  int height() const { return _h; }
  const uint8_t* data() const { return _buf; }

  void clear(bool on = false) { memset(_buf, on ? 0xFF : 0x00, _stride * _h); }

  void px(int x, int y, bool on = true) {
    if (x < 0 || y < 0 || x >= _w || y >= _h) return;
    uint8_t m = 0x80 >> (x & 7);
    uint8_t& b = _buf[y * _stride + (x >> 3)];
    if (on) b |= m; else b &= ~m;
  }
  bool get(int x, int y) const {
    if (x < 0 || y < 0 || x >= _w || y >= _h) return false;
    return _buf[y * _stride + (x >> 3)] & (0x80 >> (x & 7));
  }

  FM_NOINLINE void fill(int x, int y, int w, int h, bool on = true) {
    for (int j = y; j < y + h; j++)
      for (int i = x; i < x + w; i++) px(i, j, on);
  }
  FM_NOINLINE void rect(int x, int y, int w, int h, bool on = true) {
    fill(x, y, w, 1, on); fill(x, y + h - 1, w, 1, on);
    fill(x, y, 1, h, on); fill(x + w - 1, y, 1, h, on);
  }

  // bitmap in the same format as the canvas (rows, ceil(w/8) bytes, MSB = left); only set bits are drawn
  FM_NOINLINE void bitmap(int x, int y, const uint8_t* bits, int w, int h, bool on = true) {
    int nb = (w + 7) / 8;
    for (int r = 0; r < h; r++)
      for (int c = 0; c < w; c++)
        if (bits[r * nb + (c >> 3)] & (0x80 >> (c & 7))) px(x + c, y + r, on);
  }

  void icon(int x, int y, const FmIcon& ic, bool on = true) { bitmap(x, y, ic.bits, ic.w, ic.h, on); }

  // text with its line box starting at 'top'; returns the pen position after the last glyph
  FM_NOINLINE int text(const FmFont& f, int x, int top, const char* utf8, bool on = true) {
    int base = top + f.ascent - 1;
    for (const char* p = utf8; *p; ) {
      uint16_t cp = fmNextCodepoint(p);
      if (cp == 0xFFFF || cp > 255) continue;   // outside Latin-1 (emoji etc.): left out
      const FmGlyph* g = f.glyph(cp);
      const uint8_t* bits = f.bits + g->offset;
      int nb = (g->width + 7) / 8;
      for (int r = 0; r < g->height; r++) {
        int yy = base - g->yoff - (g->height - 1 - r);
        for (int c = 0; c < g->width; c++)
          if (bits[r * nb + (c >> 3)] & (0x80 >> (c & 7))) px(x + g->xoff + c, yy, on);
      }
      x += g->advance;
    }
    return x;
  }

  FM_NOINLINE static int textWidth(const FmFont& f, const char* utf8) {
    int w = 0;
    for (const char* p = utf8; *p; ) {
      uint16_t cp = fmNextCodepoint(p);
      if (cp == 0xFFFF || cp > 255) continue;
      w += f.glyph(cp)->advance;
    }
    return w;
  }
};
