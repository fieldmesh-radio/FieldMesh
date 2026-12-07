#pragma once
// FieldMesh UI: the frame around every page (header-only, the same for companion and repeater).
//  Large displays (height >= 128, M1): sidebar with page symbols on the left, header with a line,
//    hint line at the bottom.
//  Small displays (128x64 OLED): header, hint line with page dots at the bottom right, and a
//    carousel of page symbols for ~1 s after a page change (animated).
//  Sub screens (menus, message view ...): inverted header with a back chevron, no navigation.
//  Off-Grid: header inverted while Off-Grid is on (the "OG" box is then not needed).

#include "FmDraw.h"
#include "FmFontData.h"
#include "FmIconData.h"
#include "FmInput.h"

struct FmFonts {
  const FmFont* title;
  const FmFont* body;
  const FmFont* small;
  const FmFont* big;
  const FmFont* bold;
  const FmFont* cap;    // captions / secondary text
  const FmFont* chip;   // key labels in hint chips
  int pitch;            // line pitch of body text
  bool large;
};

inline FmFonts fmFonts(bool large) {   // inlined: with a constant only one font set is linked
  if (large) return { &fmHelvB14, &fmHelvR12, &fmHelvR10, &fmHelvB24, &fmHelvB12, &fmHelvR10, &fmHelvB08, 17, true };
  return { &fmHelvB08, &fmHelvR08, &fmHelvR08, &fmHelvB12, &fmHelvB08, &fmHelvR08, &fmTomThumb, 10, false };
}

struct FmArea { int x, y, w, b; };   // b = last usable row

struct FmStatus {
  int battPct;
  bool charging, muted;
  bool gpsOn, gpsFix;
  bool offgrid;
  bool blinkOn;                 // OLED: searching GPS ring blinks
  bool repeater, repWifi, repRoom;
  bool locked;                  // L1: joystick locked (Back x2); last, so older initialisers stay valid
};

struct FmPageTab { const FmIcon* icon; };   // nullptr = warning triangle (SOS)

struct FmFrameSpec {
  const char* title;
  bool sub;                     // sub screen: inverted header with back chevron, no navigation
  const FmPageTab* pages; int nPages, page;
  const FmHint* hints; int nHints;
  FmStatus st;
};

namespace fm {

// status icons right-aligned at xr, returns the left edge
FM_NOINLINE inline int statusIcons(FmCanvas& c, int xr, int y, bool on, bool big, const FmStatus& st) {
  int x = xr;
  if (st.repeater) {
    if (st.repWifi) { x -= 9; c.icon(x, y, fmIcon8_wifi, on); }
    if (st.repRoom) { x -= 10; c.icon(x, y, fmIcon8_chat, on); }
    return x;
  }
  int bw = big ? 20 : 14, bh = big ? 10 : 7;
  x -= bw + 2; battery(c, x, y + (big ? 1 : 0), bw, bh, st.battPct, on);
  int iy = y + (big ? 2 : 0);
  if (st.charging) { x -= 9; c.icon(x, iy, fmIcon8_bolt, on); }
  if (st.muted) { x -= 10; c.icon(x, iy, fmIcon8_volume_off, on); }
  if (st.locked) {
    static const uint8_t LOCK8[8] = { 0x3c, 0x42, 0x42, 0xff, 0xe7, 0xe7, 0xff, 0xff };   // padlock
    x -= 10; c.bitmap(x, iy, LOCK8, 8, 8, on);
  }
  if (st.gpsOn) {
    x -= 10;
    if (st.gpsFix) c.icon(x, iy, fmIcon8_target, on);
    else if (big || st.blinkOn) {
      static const uint8_t RING8[8] = { 0x3c, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3c };
      c.bitmap(x, iy, RING8, 8, 8, on);
    }
  }
  return x;
}

// page position: n small dots, the current one larger; returns the left edge
FM_NOINLINE inline int pageDots(FmCanvas& c, int xr, int yc, int n, int cur, bool on = true) {
  const int pitch = 4; int x = xr - n * pitch + 1;
  for (int i = 0; i < n; i++, x += pitch) {
    if (i == cur) c.fill(x - 1, yc - 1, 3, 3, on); else c.px(x, yc, on);
  }
  return xr - n * pitch - 1;
}

// hint chips: inverted key label, then the meaning
FM_NOINLINE inline void hints(FmCanvas& c, const FmFonts& f, const FmHint* h, int n, int x, int top, int maxw) {
  if (n <= 0) return;
  const FmFont& tf = *f.cap;
  const FmFont& cf = *f.chip;
  int ch = f.large ? cf.lineHeight() + 1 : 7, th = tf.lineHeight();
  int cy = top + (th - ch > 0 ? (th - ch) / 2 : 0);
  int end = x + maxw, cx = x;
  for (int i = 0; i < n; i++) {
    const char* lbl = fmKeyLabel(h[i].key);   // marked FM_T in FmInput.h
    bool tri = h[i].key == FM_KEY_DOWN;
    int lw = tri ? 5 : FmCanvas::textWidth(cf, lbl) - 1;
    int cw = lw + (f.large ? 6 : 4);
    if (cx + cw > end) break;
    char buf[40];
    fmFit(buf, sizeof(buf), tf, fmTr(h[i].text), end - (cx + cw + (f.large ? 4 : 3)));
    if (!buf[0] || !strcmp(buf, "...")) break;   // no room for the word: leave out the chip too
    rfill(c, cx, cy, cw, ch);
    if (tri) { for (int r = 0; r < 3; r++) c.fill(cx + 2 + r, cy + 2 + r, 5 - 2 * r, 1, false); }
    else c.text(cf, cx + (f.large ? 3 : 2), cy + 1, lbl, false);
    cx += cw + (f.large ? 4 : 3);
    cx = c.text(tf, cx, top, buf) + (f.large ? 9 : 5);
  }
}

}  // namespace fm

// Draws the frame; returns the content area.
FM_NOINLINE inline FmArea fmDrawFrame(FmCanvas& c, const FmFonts& f, const FmFrameSpec& s) {
  using namespace fm;
  const int W = c.width(), H = c.height();
  c.clear();
  bool inv = s.sub || s.st.offgrid;   // Off-Grid banner: inverted header
  if (f.large) {
    const int SW = 30;
    bool side = !s.sub && s.nPages > 0;
    int cx = side ? SW + 4 : 4, cr = W - 4, cw = cr - cx;
    if (side) {
      const int slot = (H - 4) / s.nPages < 28 ? (H - 4) / s.nPages : 28, y0 = (H - slot * s.nPages) / 2;
      c.fill(SW, 0, 1, H);
      for (int i = 0; i < s.nPages; i++) {
        int y = y0 + i * slot;
        bool act = i == s.page;
        if (act) rfill(c, 2, y + 1, SW - 4, slot - 2);
        pageIcon(c, (SW - 16) / 2, y + 6, s.pages[i].icon, 16, !act);
      }
    }
    const int hh = 22;
    int hx = s.sub ? 0 : cx - (side ? 3 : 4), hw = s.sub ? W : cw + 7 + (side ? 0 : 1);
    if (inv) c.fill(hx, 0, hw, hh);
    int tx = cx;
    if (s.sub) { c.icon(4, 7, fmIcon8_chevron_left, false); tx = 15; }
    int il = statusIcons(c, (s.sub ? W : cr + 3) - 2, 5, !inv, true, s.st);
    textFit(c, *f.title, tx, 3, s.title ? fmTr(s.title) : "", il - tx - 4, !inv);
    if (!inv) c.fill(cx - 1, hh - 1, cw + 2, 1);
    int bottom = H;
    if (s.nHints > 0) {
      bottom -= 17;
      dots(c, s.sub ? 0 : cx - 1, bottom, s.sub ? W : cw + 2);
      hints(c, f, s.hints, s.nHints, s.sub ? 4 : cx, bottom + 2, s.sub ? W - 8 : cw);
    }
    return s.sub ? FmArea{ 6, hh + 6, W - 12, bottom - 4 } : FmArea{ cx, hh + 6, cw, bottom - 4 };
  }

  // small OLED
  int th = f.title->lineHeight() + 1;
  int hh = th > 9 ? th : 9;
  if (inv) c.fill(0, 0, W, hh);
  int tx = inv ? 1 : 0;
  if (s.sub) { c.icon(0, (hh - 8) / 2, fmIcon8_chevron_left, false); tx = 9; }
  int il = statusIcons(c, W - 1, (hh - 8) / 2 > 0 ? (hh - 8) / 2 : 0, !inv, false, s.st);
  bool dotsInHint = !s.sub && s.nPages > 1;
  textFit(c, *f.title, tx, (hh - th + 1) / 2 > 0 ? (hh - th + 1) / 2 : 0, s.title ? fmTr(s.title) : "", il - tx - 3, !inv);
  if (!inv) c.fill(0, hh, W, 1);
  int bottom = H;
  if (s.nHints > 0 || dotsInHint) {
    bottom = H - f.small->lineHeight() - 1;
    dots(c, 0, bottom, W);
    int hw = W;
    if (dotsInHint) hw = pageDots(c, W - 1, bottom + 2 + f.small->lineHeight() / 2 - 1, s.nPages, s.page) - 3;
    hints(c, f, s.hints, s.nHints, 0, bottom + 2, hw);
  }
  return FmArea{ 0, hh + 2, W, bottom - 3 };
}

// OLED: carousel of page symbols over the lower part, shown for ~1 s after a page change.
// shift = animation offset in slots (from -1/+1 towards 0).
FM_NOINLINE inline void fmDrawCarousel(FmCanvas& c, const FmPageTab* pages, int n, int page, float shift) {
  using namespace fm;
  const int W = c.width(), H = 24, y0 = c.height() - H, SL = 24;
  c.fill(0, y0, W, H, false); c.fill(0, y0, W, 1);
  for (int k = -3; k <= 3; k++) {
    int i = ((page + k) % n + n) % n;
    float pos = k + shift, ap = pos < 0 ? -pos : pos;
    float dist = ap < 1 ? ap : 1;
    int size = (int)(16 - 8 * dist + 0.5f);
    float cxp = W / 2 + pos * SL;
    int x = (int)(cxp - size / 2.0f + 0.5f), y = y0 + 3 + (16 - size + 1) / 2;
    if (x < -16 || x > W) continue;
    pageIcon(c, x, y, pages[i].icon, size);
  }
  pageDots(c, W / 2 + n * 4 / 2, c.height() - 2, n, page);
}

// short message in a double frame in the middle of the screen
FM_NOINLINE inline void fmDrawToast(FmCanvas& c, const FmFonts& f, const char* msg) {
  using namespace fm;
  const FmFont& fid = f.large ? fmHelvB12 : *f.bold;
  msg = fmTr(msg);
  int w = FmCanvas::textWidth(fid, msg) + (f.large ? 20 : 10), h = fid.lineHeight() + (f.large ? 10 : 5);
  if (w > c.width() - 4) w = c.width() - 4;
  int x = (c.width() - w + 1) / 2, y = (c.height() - h + 1) / 2;
  c.fill(x - 2, y - 2, w + 4, h + 4, false);
  rrect(c, x, y, w, h); rrect(c, x + 1, y + 1, w - 2, h - 2);
  char buf[48];
  textC(c, fid, c.width() / 2, y + (f.large ? 5 : 3), fmFit(buf, sizeof(buf), fid, msg, w - 6));
}
