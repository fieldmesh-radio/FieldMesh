#pragma once
// FieldMesh UI: test pattern for the first hardware check of the new frame buffer.
//
// Everything in it is asymmetric, so a mirrored, flipped, byte-swapped or shifted output is obvious:
//  - a 1 px frame on all four edges (nothing cut off, no offset)
//  - corner digits 1 2 / 4 3, clockwise from the top left
//  - a large "F" and the arrow icon (16 px = 2 bytes per row) both pointing right
//  - umlauts and descenders in the small font
// Expected result on the device: exactly what tools/fm-ui renders on the host (see unit test).

#include "FmCanvas.h"
#include "FmFontData.h"
#include "FmIconData.h"

inline void fmDrawTestPattern(FmCanvas& c) {
  const bool big = c.height() >= 128;
  const FmFont& small = big ? fmHelvR12 : fmHelvR08;
  const FmFont& large = big ? fmHelvB24 : fmHelvB12;
  const int W = c.width(), H = c.height();

  c.clear();
  c.rect(0, 0, W, H);

  // corner digits, clockwise: 1 top left, 2 top right, 3 bottom right, 4 bottom left
  const int m = 3;
  c.text(small, m, m, "1");
  c.text(small, W - m - FmCanvas::textWidth(small, "2"), m, "2");
  c.text(small, W - m - FmCanvas::textWidth(small, "3"), H - m - small.lineHeight(), "3");
  c.text(small, m, H - m - small.lineHeight(), "4");

  // middle: large F + arrow icon, both pointing right
  int fw = FmCanvas::textWidth(large, "F");
  int gx = (W - (fw + 6 + 16)) / 2;
  int gy = big ? H / 2 - large.lineHeight() : (H - large.lineHeight()) / 2 - 6;
  c.text(large, gx, gy, "F");
  c.icon(gx + fw + 6, gy + (large.lineHeight() - 16) / 2, fmIcon16_fm_test_arrow);

  // umlauts, sharp s and descenders (Latin-1 from UTF-8 source text)
  const char* t = "\xC3\x84g \xC3\x96\xC3\x9C\xC3\x9F 2.4";   // "Äg ÖÜß 2.4"
  int tw = FmCanvas::textWidth(small, t);
  c.text(small, (W - tw) / 2, gy + large.lineHeight() + (big ? 8 : 1), t);
}
