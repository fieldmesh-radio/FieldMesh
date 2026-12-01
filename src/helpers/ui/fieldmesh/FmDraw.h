#pragma once
// FieldMesh UI: drawing vocabulary shared by all pages (header-only).
// Rounded boxes, dotted rules, discs, the procedural warning triangle, scaled icons, the battery,
// the on/off switch, signal bars, name badges and text alignment helpers.

#include "FmCanvas.h"
#include "FmText.h"

namespace fm {

FM_NOINLINE inline void rrect(FmCanvas& c, int x, int y, int w, int h, bool on = true) {
  c.fill(x + 1, y, w - 2, 1, on); c.fill(x + 1, y + h - 1, w - 2, 1, on);
  c.fill(x, y + 1, 1, h - 2, on); c.fill(x + w - 1, y + 1, 1, h - 2, on);
}
FM_NOINLINE inline void rfill(FmCanvas& c, int x, int y, int w, int h, bool on = true) {
  c.fill(x + 1, y, w - 2, h, on); c.fill(x, y + 1, 1, h - 2, on); c.fill(x + w - 1, y + 1, 1, h - 2, on);
}
FM_NOINLINE inline void dots(FmCanvas& c, int x, int y, int w, bool on = true) {
  for (int i = x; i < x + w; i += 2) c.px(i, y, on);
}

// filled disc or 1 px ring of radius r
FM_NOINLINE inline void disc(FmCanvas& c, int cx, int cy, int r, bool filled, bool on = true) {
  float o = (r + 0.5f) * (r + 0.5f), in = (r - 0.5f) * (r - 0.5f);
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++) {
      int d2 = x * x + y * y;
      if (d2 <= o && (filled || d2 >= in)) c.px(cx + x, cy + y, on);
    }
}

// Symmetric warning triangle of any size (odd width, centred "!"). Open Iconic's 16 px triangle has
// no centre column, so its "!" sits off-centre.
FM_NOINLINE inline void warnIcon(FmCanvas& c, int x, int y, int s, bool on = true) {
  int W = (s % 2) ? s : s - 1;
  int cx = x + (W - 1) / 2;
  int H = (s * 92 + 50) / 100; if (H < 5) H = 5;
  int top = y + (s - H);
  for (int r = 0; r < H; r++) {
    int half = (r * (W - 1) + (H - 1)) / (2 * (H - 1));   // round(r * ((W-1)/2) / (H-1))
    c.fill(cx - half, top + r, 2 * half + 1, 1, on);
  }
  int bw = s >= 30 ? 5 : s >= 14 ? 3 : 1, hb = (bw - 1) / 2;
  int b0 = top + (H * 36 + 50) / 100, b1 = top + (H * 70 + 50) / 100;
  int d0 = top + (H * 78 + 50) / 100, d1 = top + H - ((H * 10 + 50) / 100 > 1 ? (H * 10 + 50) / 100 : 1);
  c.fill(cx - hb, b0, bw, b1 - b0 > 1 ? b1 - b0 : 1, !on);
  c.fill(cx - hb, d0, bw, d1 - d0 > 1 ? d1 - d0 : 1, !on);
}

// icon scaled to s x s (nearest neighbour), used by the OLED carousel and large symbols
FM_NOINLINE inline void iconScaled(FmCanvas& c, int x, int y, const FmIcon& ic, int s, bool on = true) {
  if (s == ic.w && s == ic.h) { c.icon(x, y, ic, on); return; }
  int nb = (ic.w + 7) / 8;
  for (int j = 0; j < s; j++)
    for (int i = 0; i < s; i++) {
      int sx = i * ic.w / s, sy = j * ic.h / s;
      if (ic.bits[sy * nb + (sx >> 3)] & (0x80 >> (sx & 7))) c.px(x + i, y + j, on);
    }
}

// page symbol: an icon, or the procedural warning triangle when ic is null
FM_NOINLINE inline void pageIcon(FmCanvas& c, int x, int y, const FmIcon* ic, int s, bool on = true) {
  if (ic) iconScaled(c, x, y, *ic, s, on); else warnIcon(c, x, y, s, on);
}

FM_NOINLINE inline void battery(FmCanvas& c, int x, int y, int w, int h, int pct, bool on = true) {
  c.rect(x, y, w, h, on);
  c.fill(x + w, y + 2, 2, h - 4, on);
  int f = (pct * (w - 4) + 50) / 100;
  if (f > 0) c.fill(x + 2, y + 2, f, h - 4, on);
}

// pill switch: on = filled track with the knob on the right, off = outline with the knob on the left
FM_NOINLINE inline void toggleSw(FmCanvas& c, int x, int y, int w, int h, bool isOn, bool on = true) {
  int r = h / 2;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int cx = i < r ? r : i > w - 1 - r ? w - 1 - r : i;
      float dx = (float)(i - cx), dy = j - (h - 1) / 2.0f, d2 = dx * dx + dy * dy;
      bool inside = d2 <= (r + 0.2f) * (r + 0.2f), edge = d2 >= (float)((r - 1) * (r - 1));
      if (inside && (isOn || edge)) c.px(x + i, y + j, on);
    }
  int kx = isOn ? x + w - 1 - r : x + r, ky = y + (h - 1) / 2;
  disc(c, kx, ky, r - 2, true, isOn ? !on : on);
}

// signal bars 0..4, yb = bottom line
FM_NOINLINE inline void bars(FmCanvas& c, int x, int yb, int n, bool big) {
  int w = big ? 3 : 2, h0 = big ? 4 : 2, dh = big ? 3 : 2;
  for (int i = 0; i < 4; i++) {
    int h = h0 + i * dh, bx = x + i * (w + 1);
    if (i < n) c.fill(bx, yb - h + 1, w, h); else c.fill(bx, yb, w, 1);
  }
}
FM_NOINLINE inline int snrBars(float snr) { return snr >= 5 ? 4 : snr >= 0 ? 3 : snr >= -5 ? 2 : snr >= -10 ? 1 : 0; }

// GPS state symbol: target when fixed, empty double ring while searching
FM_NOINLINE inline void gpsRing(FmCanvas& c, int cx, int cy, int r, bool fix) {
  disc(c, cx, cy, r, false); disc(c, cx, cy, r - 1, false);
  if (fix) { disc(c, cx, cy, r - 4, false); disc(c, cx, cy, r - 7 > 1 ? r - 7 : 1, true); }
}

FM_NOINLINE inline int textR(FmCanvas& c, const FmFont& f, int xr, int top, const char* s, bool on = true) {
  return c.text(f, xr - FmCanvas::textWidth(f, s), top, s, on);
}
FM_NOINLINE inline int textC(FmCanvas& c, const FmFont& f, int xc, int top, const char* s, bool on = true) {
  return c.text(f, xc - FmCanvas::textWidth(f, s) / 2, top, s, on);
}
// text centred in the box x .. x+w (odd remainders go to the right, like Math.round in the prototype)
FM_NOINLINE inline int textCB(FmCanvas& c, const FmFont& f, int x, int w, int top, const char* s, bool on = true) {
  int d = w - FmCanvas::textWidth(f, s);
  return c.text(f, x + (d >= 0 ? (d + 1) / 2 : -((-d) / 2)), top, s, on);
}
// text shortened with "..." to maxw
FM_NOINLINE inline int textFit(FmCanvas& c, const FmFont& f, int x, int top, const char* s, int maxw, bool on = true) {
  char buf[72];
  return c.text(f, x, top, fmFit(buf, sizeof(buf), f, s, maxw), on);
}
FM_NOINLINE inline int textN(FmCanvas& c, const FmFont& f, int x, int top, const char* s, size_t n, bool on = true) {
  char buf[96];
  if (n >= sizeof(buf)) n = sizeof(buf) - 1;
  memcpy(buf, s, n); buf[n] = 0;
  return c.text(f, x, top, buf, on);
}

// round badge with the first letter/digit of the name (upper case), filled = online
FM_NOINLINE inline void avatar(FmCanvas& c, const FmFont& f, int cx, int cy, int r, const char* name, bool filled) {
  char ch[3] = "?";
  for (const char* p = name; *p; ) {
    uint16_t cp = fmNextCodepoint(p);
    bool alnum = (cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
                 (cp >= 0xC0 && cp <= 0xFF && cp != 0xD7 && cp != 0xF7);
    if (!alnum) continue;
    if (cp >= 'a' && cp <= 'z') cp -= 32;
    if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 32;   // Latin-1 lower -> upper
    if (cp < 0x80) { ch[0] = (char)cp; ch[1] = 0; }
    else { ch[0] = (char)(0xC0 | (cp >> 6)); ch[1] = (char)(0x80 | (cp & 0x3F)); ch[2] = 0; }
    break;
  }
  disc(c, cx, cy, r, true, true);
  if (!filled) disc(c, cx, cy, r - 2, true, false);
  int w = FmCanvas::textWidth(f, ch);
  c.text(f, cx - w / 2, cy - (f.ascent - 4 + 1) / 2 - 3, ch, !filled);
}

}  // namespace fm
