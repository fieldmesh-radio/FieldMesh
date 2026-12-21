#pragma once
// FieldMesh UI: content of the companion pages and screens (header-only, host-testable).
// Every function draws into the content area returned by fmDrawFrame() from a small view struct, so
// the UI code only collects data and the drawing can be checked on the host (test/test_fieldmesh_ui).
// Layouts follow the clickable prototype (claude/uiproto, decisions in PLAN_v2.4.md).
// Names passed in must already be display names (fmDisplayName: Latin-1 only, key fallback).

#include "FmFrame.h"
#include "FmLogoData.h"

#define FM_ONLINE_SECS 1800   // "online" = heard within 30 min (same window as the Start page counter)

// ---------------------------------------------------------------- start screen (splash)
// Logo, FieldMesh version, the MeshCore version it is based on and the build date. No frame.
FM_NOINLINE inline void fmDrawSplash(FmCanvas& c, const FmFonts& f, const char* fmVersion,
                                     const char* mcVersion, const char* buildDate) {
  using namespace fm;
  char t[40];
  snprintf(t, sizeof(t), "MeshCore %s", mcVersion);
  const int cx = c.width() / 2;
  if (f.large) {
    const FmIcon& logo = fmLogoLarge;
    int y = 58;
    c.icon(cx - logo.w / 2, y, logo);
    y += logo.h + 22;
    const FmFont& vf = FmCanvas::textWidth(*f.title, fmVersion) <= c.width() - 8 ? *f.title : *f.bold;
    textC(c, vf, cx, y, fmVersion);
    y += 24;
    textC(c, *f.cap, cx, y, t);
    textC(c, *f.cap, cx, c.height() - 22, buildDate);
  } else {
    const FmIcon& logo = fmLogoSmall;
    c.icon(cx - logo.w / 2, 4, logo);
    const FmFont& vf = FmCanvas::textWidth(*f.bold, fmVersion) <= c.width() ? *f.bold : *f.body;
    textC(c, vf, cx, 28, fmVersion);
    textC(c, *f.body, cx, 40, t);
    textC(c, *f.body, cx, 52, buildDate);
  }
}

// ---------------------------------------------------------------- empty state
FM_NOINLINE inline void fmDrawEmpty(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmIcon& ic16, const FmIcon& ic8, const char* t) {
  using namespace fm;
  int cy = (a.y + a.b + 1) / 2, xc = a.x + a.w / 2;
  t = fmTr(t);
  if (f.large) { c.icon(xc - 8, cy - 22, ic16); textCB(c, *f.body, a.x, a.w, cy, t); }
  else { c.icon(xc - 4, cy - 10, ic8); textCB(c, *f.body, a.x, a.w, cy, t); }
}

// ---------------------------------------------------------------- Start
struct FmStartView {
  bool appConn;            // app connected: messages and favourites live in the app
  int unread;
  int online;              // nodes heard within 30 min
  const char* favName;     // latest favourite with a message, nullptr = none
  uint32_t favAge;         // seconds
  bool gpsShare, offgrid;
};

namespace fm {
FM_NOINLINE inline void modeChips(FmCanvas& c, const FmFont& fid, int x, int y, int h, int maxX, bool big, bool share, bool og) {
  struct Chip { const FmIcon* ic; const char* t; } chips[2];
  int n = 0;
  if (share) chips[n++] = { &fmIcon8_fm_marker, FM_T("GPS share") };
  if (og) chips[n++] = { &fmIcon8_signal, FM_T("Off-Grid") };
  if (big) {   // small icon inside the chip only if all chips still fit
    int all = -5;
    for (int i = 0; i < n; i++) all += FmCanvas::textWidth(fid, chips[i].t) + 6 + 8 + 4 + 5;
    if (all > maxX - x) big = false;
  }
  for (int i = 0; i < n; i++) {
    int w = FmCanvas::textWidth(fid, chips[i].t) + (big ? 6 + 8 + 4 : 6);
    if (x + w > maxX) break;
    rfill(c, x, y, w, h);
    int tx = x + 3;
    if (big) { c.icon(x + 4, y + (h - 8) / 2, *chips[i].ic, false); tx = x + 4 + 8 + 3; }
    c.text(fid, tx, y + (big ? 1 : 0), chips[i].t, false);
    x += w + (big ? 5 : 3);
  }
}
}  // namespace fm

FM_NOINLINE inline void fmDrawStart(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmStartView& v) {
  using namespace fm;
  char nStr[8], buf[24];
  fmCount99(nStr, sizeof(nStr), v.unread);
  const char* fav = v.appConn ? nullptr : v.favName;
  if (f.large) {
    const FmFont& cap = *f.cap;
    const int X = a.x, R = a.x + a.w, gap = 5, tw = (a.w - gap) / 2, y0 = a.y;
    const int fh = 46, free = a.b - 15 - 6 - y0;
    const int th = free - fh - gap < 72 ? free - fh - gap : 72;
    auto tile = [&](int x, const FmIcon& ic, const char* val, const char* label) {
      rrect(c, x, y0, tw, th);
      c.icon(x + 5, y0 + 5, ic);
      const FmFont& vf = FmCanvas::textWidth(*f.big, val) <= tw - 10 ? *f.big : *f.title;
      // keep the whole line box (descenders too, e.g. "App") a few pixels above the bottom border
      c.text(vf, x + 5, y0 + th - vf.lineHeight() - 4, val);
      textR(c, cap, x + tw - 5, y0 + 6, label);
    };
    if (v.appConn) tile(X, fmIcon16_bluetooth, FM_T("App"), FM_T("on"));
    else tile(X, fmIcon16_envelope_closed, nStr, FM_T("new"));
    snprintf(buf, sizeof(buf), "%d", v.online);
    tile(X + tw + gap, fmIcon16_people, buf, FM_T("online"));
    int y = y0 + th + gap;
    rrect(c, X, y, a.w, fh);
    c.icon(X + 5, y + 15, fmIcon16_star);
    if (v.appConn) c.text(cap, X + 27, y + 15, FM_T("In the app"));
    else if (fav) {
      char age[12], r[20];
      snprintf(r, sizeof(r), FM_T("%s ago"), fmAgeShort(age, sizeof(age), v.favAge));
      int rw = FmCanvas::textWidth(cap, r);
      textFit(c, *f.bold, X + 27, y + 6, fav, a.w - 32 - rw - 6);
      textR(c, cap, R - 5, y + 8, r);
      c.text(cap, X + 27, y + 23, FM_T("last favourite"));
    } else c.text(cap, X + 27, y + 15, FM_T("No favourite yet"));
    modeChips(c, fmHelvB10, X, a.b - 15, 16, R, true, v.gpsShare, v.offgrid);
    return;
  }
  // OLED: three lines; mode chips sit on the bottom edge of the content area
  int y = a.y;
  if (v.appConn) {
    c.icon(a.x, y + 2, fmIcon8_bluetooth);
    c.text(*f.bold, a.x + 10, y, FM_T("App"));
  } else {
    c.icon(a.x, y + 2, fmIcon8_envelope_closed);
    int x2 = c.text(*f.bold, a.x + 10, y, nStr);
    c.text(*f.body, x2 + 3, y, FM_T("new"));
  }
  {
    char full[20]; snprintf(buf, sizeof(buf), "%d", v.online); snprintf(full, sizeof(full), FM_T("%d online"), v.online);
    const char* t = FmCanvas::textWidth(*f.body, full) <= 64 - 11 ? full : buf;
    int tx = a.x + a.w - FmCanvas::textWidth(*f.body, t);
    c.icon(tx - 10, y + 2, fmIcon8_people); c.text(*f.body, tx, y, t);
  }
  y += f.pitch + 1;
  if (fav) {
    char age[12];
    c.icon(a.x, y + 2, fmIcon8_star);
    fmAgeShort(age, sizeof(age), v.favAge);
    int rw = FmCanvas::textWidth(*f.body, age);
    textFit(c, *f.body, a.x + 10, y, fav, a.w - 10 - rw - 4);
    textR(c, *f.body, a.x + a.w, y, age);
  } else if (v.appConn) c.text(*f.body, a.x + 10, y, FM_T("connected"));
  const int ch = 11;
  modeChips(c, *f.body, a.x, a.b - ch + 1, ch, a.x + a.w, false, v.gpsShare, v.offgrid);
}

// ---------------------------------------------------------------- Heard
struct FmHeardRow { const char* name; uint32_t age; };

FM_NOINLINE inline void fmDrawHeard(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmHeardRow* list, int n) {
  using namespace fm;
  char t[24], age[16];
  if (n <= 0) { fmDrawEmpty(c, f, a, fmIcon16_people, fmIcon8_people, FM_T("Nobody heard yet")); return; }
  if (f.large) {   // two lines per node: dot (online), bold name, "heard 3 min ago"
    const int rh = 36; int y = a.y;
    for (int i = 0; i < n && y + 32 <= a.b; i++, y += rh) {
      disc(c, a.x + 4, y + 9, 4, list[i].age <= FM_ONLINE_SECS);
      textFit(c, *f.bold, a.x + 15, y + 1, list[i].name, a.w - 15);
      snprintf(t, sizeof(t), FM_T("heard %s"), fmAgeLong(age, sizeof(age), list[i].age));
      c.text(*f.cap, a.x + 15, y + 18, t);
      if (i < n - 1 && y + rh + 32 <= a.b) dots(c, a.x, y + rh - 2, a.w);
    }
    return;
  }
  int y = a.y;
  for (int i = 0; i < n; i++) {
    if (y + f.body->lineHeight() - 2 > a.b) break;
    fmAgeShort(age, sizeof(age), list[i].age);
    int rw = FmCanvas::textWidth(*f.body, age);
    disc(c, a.x + 2, y + 5, 2, list[i].age <= FM_ONLINE_SECS);
    textFit(c, *f.body, a.x + 8, y, list[i].name, a.w - 8 - rw - 4);
    textR(c, *f.body, a.x + a.w, y, age);
    y += f.pitch + 1;
  }
}

// ---------------------------------------------------------------- Group (favourites)
struct FmFavRow {
  const char* name;
  uint32_t age;
  int hops;            // -1 = unknown
  bool hasPos;         // the contact sent a position
  uint32_t metres;     // distance (only meaningful with hasPos and an own fix)
  const char* pos;     // "48.71301, 9.00211" or nullptr
  const char* dm;      // state of the last direct message ("sending 2/5", "delivered" ...) or nullptr
};

namespace fm {
// distance text: nullptr = contact has no position, "---" = no own fix
FM_NOINLINE inline const char* favDist(char* out, size_t sz, const FmFavRow& m, bool ownFix) {
  if (!m.hasPos) return nullptr;
  if (!ownFix) { snprintf(out, sz, "---"); return out; }
  return fmDistance(out, sz, m.metres);
}
}  // namespace fm

FM_NOINLINE inline void fmDrawGroup(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmFavRow* list, int n, bool ownFix) {
  using namespace fm;
  char dv[16], age[16], hp[12], sub[64], more[32];
  if (n <= 0) { fmDrawEmpty(c, f, a, fmIcon16_star, fmIcon8_star, FM_T("No favourites yet")); return; }
  if (f.large) {
    const int rh = 36, maxRows = 4;
    int shown = n > maxRows ? maxRows - 1 : n, y = a.y;
    for (int i = 0; i < shown; i++, y += rh) {
      const FmFavRow& m = list[i];
      bool on = m.age <= FM_ONLINE_SECS;
      const char* d = favDist(dv, sizeof(dv), m, ownFix);
      avatar(c, fmHelvB12, a.x + 13, y + 15, 13, m.name, on);
      const FmFont& nf = on ? *f.bold : *f.body;
      int dw = d ? FmCanvas::textWidth(*f.bold, d) : 0;
      textFit(c, nf, a.x + 32, y + 1, m.name, a.w - 32 - dw - 6);
      if (d) textR(c, *f.bold, a.x + a.w, y + 1, d);
      fmAgeLong(age, sizeof(age), m.age); fmHops(hp, sizeof(hp), m.hops);
      snprintf(sub, sizeof(sub), "%s%s%s%s", age, hp[0] ? " \xC2\xB7 " : "", hp, m.hasPos ? "" : FM_T(" \xC2\xB7 no position"));
      textFit(c, *f.cap, a.x + 32, y + 17, sub, a.w - 32);
      if (i < n - 1) dots(c, a.x + 32, y + rh - 1, a.w - 32);
    }
    if (shown < n) { snprintf(more, sizeof(more), FM_T("+%d more in the menu"), n - shown); c.text(*f.cap, a.x + 32, y + 8, more); }
    return;
  }
  const int P = f.pitch + 1, rows = (a.b - a.y + 3) / P;
  int shown = n > rows ? rows - 1 : n, y = a.y;
  for (int i = 0; i < shown; i++, y += P) {
    const FmFavRow& m = list[i];
    const char* d = favDist(dv, sizeof(dv), m, ownFix);
    char r[32];
    if (d) {   // "115m 3m" (no space inside the distance)
      char dd[16]; size_t k = 0;
      for (const char* p = d; *p && k + 1 < sizeof(dd); p++) if (*p != ' ') dd[k++] = *p;
      dd[k] = 0;
      snprintf(r, sizeof(r), "%s %s", dd, fmAgeShort(age, sizeof(age), m.age));
    } else snprintf(r, sizeof(r), "- %s", fmAgeShort(age, sizeof(age), m.age));
    int rw = FmCanvas::textWidth(*f.body, r);
    disc(c, a.x + 2, y + 5, 2, m.age <= FM_ONLINE_SECS);
    textFit(c, *f.body, a.x + 8, y, m.name, a.w - 8 - rw - 4);
    textR(c, *f.body, a.x + a.w, y, r);
  }
  if (shown < n) { snprintf(more, sizeof(more), FM_T("+%d more in the menu"), n - shown); c.text(*f.body, a.x + 8, y, more); }
}

// "All favourites": one line per contact, selected line inverted
FM_NOINLINE inline void fmDrawFavList(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmFavRow* list, int n, int sel, bool ownFix) {
  using namespace fm;
  const bool big = f.large;
  const int P = f.pitch, mh = big ? P + 2 : P + 1;
  int y = a.y + (big ? 0 : 1);
  int vis = (a.b - a.y + 2) / mh; if (vis < 1) vis = 1;
  int first = sel - vis + 1; if (first < 0) first = 0;
  if (first > n - vis) first = n - vis > 0 ? n - vis : 0;
  char dv[16];
  for (int i = first; i < n && i < first + vis; i++, y += mh) {
    const FmFavRow& m = list[i];
    bool s = i == sel, v = !s, on = m.age <= FM_ONLINE_SECS;
    if (s) rfill(c, a.x - 2, y - 1, a.w + 4, mh);
    const char* d = favDist(dv, sizeof(dv), m, ownFix);
    if (!d) d = "-";
    int rw = FmCanvas::textWidth(*f.body, d), ty = big ? y : y - 1;
    disc(c, a.x + (big ? 4 : 2), ty + (big ? 8 : 5), big ? 3 : 2, on, v);
    textFit(c, *f.body, a.x + (big ? 13 : 8), ty, m.name, a.w - (big ? 13 : 8) - rw - 6, v);
    textR(c, *f.body, a.x + a.w - 2, ty, d, v);
  }
}

// contact details: everything the contact list knows (read only)
FM_NOINLINE inline void fmDrawFavInfo(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmFavRow& m, bool ownFix) {
  using namespace fm;
  char dv[16], age[24], hp[16], t[48];
  bool on = m.age <= FM_ONLINE_SECS;
  fmAgeLong(age, sizeof(age), m.age); fmHops(hp, sizeof(hp), m.hops);
  if (f.large) {
    int y = a.y;
    const char* d = m.hasPos ? (ownFix ? fmDistance(dv, sizeof(dv), m.metres) : FM_T("No own GPS fix")) : FM_T("No position");
    bool bigv = m.hasPos && ownFix;
    c.text(bigv ? *f.big : *f.bold, a.x, y, d);
    y += bigv ? f.big->lineHeight() + 2 : 22;
    dots(c, a.x, y, a.w); y += 6;
    struct Row { const char* k; const char* v; } rows[4];
    int nr = 0;
    snprintf(t, sizeof(t), "%s%s", age, on ? "" : FM_T(" (offline)"));
    rows[nr++] = { FM_T("Last heard"), t };
    rows[nr++] = { FM_T("Path"), hp[0] ? hp : FM_T("unknown") };
    rows[nr++] = { FM_T("Position"), m.pos ? m.pos : FM_T("none") };
    if (m.dm) rows[nr++] = { FM_T("Your message"), m.dm };
    for (int i = 0; i < nr; i++) {
      if (y + 14 > a.b) break;
      c.text(*f.cap, a.x, y, rows[i].k);
      if (rows[i].k[0] == 'P' && rows[i].k[1] == 'o' && m.pos) { y += 14; c.text(*f.body, a.x, y, m.pos); y += 22; }
      else { char b[48]; textR(c, *f.body, a.x + a.w, y - 2, fmFit(b, sizeof(b), *f.body, rows[i].v, a.w - 70)); y += 22; }
    }
    return;
  }
  int y = a.y; const int P = f.pitch + 1;
  c.text(*f.bold, a.x, y, m.hasPos ? (ownFix ? fmDistance(dv, sizeof(dv), m.metres) : FM_T("no GPS fix")) : FM_T("No position"));
  textR(c, *f.body, a.x + a.w, y, age); y += P;
  snprintf(t, sizeof(t), "%s \xC2\xB7 %s", on ? FM_T("online") : FM_T("offline"), hp[0] ? hp : FM_T("path unknown"));
  c.text(*f.body, a.x, y, t); y += P;
  if (m.dm) { snprintf(t, sizeof(t), FM_T("Msg: %s"), m.dm); textFit(c, *f.bold, a.x, y, t, a.w); }
  else if (m.pos) textFit(c, *f.body, a.x, y, m.pos, a.w);
}

// ---------------------------------------------------------------- Radio
struct FmRadioView {
  const char* freq;   // "869.618"
  const char* bw;     // "62.5"
  int sf, cr, txDbm, noiseDbm;
  bool offgrid;
  uint32_t floodTx, relaySkipped;
};

FM_NOINLINE inline void fmDrawRadio(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmRadioView& r) {
  using namespace fm;
  char t[32];
  if (f.large) {
    const FmFont& cap = *f.cap;
    int y = a.y;
    int x2 = c.text(*f.big, a.x, y - 2, r.freq);
    c.text(*f.body, x2 + 4, y + 12, "MHz");
    y += 32;
    if (r.offgrid) {
      int w = FmCanvas::textWidth(fmHelvB10, FM_T("Off-Grid")) + 8;
      rfill(c, a.x, y, w, 15); c.text(fmHelvB10, a.x + 4, y + 1, FM_T("Off-Grid"), false);
    } else c.text(cap, a.x, y, FM_T("Normal network"));
    // Off-Grid has two more rows: tighter spacing so the last row stays above the hint line
    const int rowP = r.offgrid ? 15 : 17;
    y += r.offgrid ? 18 : 20;
    const int gap = 4, tw = (a.w - 2 * gap) / 3, th = 34;
    char sf[8], cr[8];
    snprintf(sf, sizeof(sf), "%d", r.sf); snprintf(cr, sizeof(cr), "%d", r.cr);
    const char* vals[3] = { r.bw, sf, cr };
    const char* labs[3] = { FM_T("BW kHz"), "SF", "CR" };
    for (int i = 0; i < 3; i++) {
      int x = a.x + i * (tw + gap);
      rrect(c, x, y, tw, th);
      textCB(c, *f.bold, x, tw, y + 3, vals[i]);
      textCB(c, cap, x, tw, y + 17, labs[i]);
    }
    y += th + (r.offgrid ? 3 : 5);
    snprintf(t, sizeof(t), "%d dBm", r.txDbm);
    c.text(cap, a.x, y + 1, FM_T("TX power")); textR(c, *f.bold, a.x + a.w, y - 1, t); y += rowP;
    snprintf(t, sizeof(t), "%d dBm", r.noiseDbm);
    c.text(cap, a.x, y + 1, FM_T("Noise floor")); textR(c, *f.bold, a.x + a.w, y - 1, t); y += rowP;
    if (r.offgrid) {
      snprintf(t, sizeof(t), "%u", (unsigned)r.floodTx);
      c.text(cap, a.x, y + 1, FM_T("Flood TX")); textR(c, *f.bold, a.x + a.w, y - 1, t); y += rowP;
      snprintf(t, sizeof(t), "%u", (unsigned)r.relaySkipped);
      c.text(cap, a.x, y + 1, FM_T("Relay skipped")); textR(c, *f.bold, a.x + a.w, y - 1, t);
    }
    return;
  }
  const int P = f.pitch + 1; int y = a.y;
  int x2 = c.text(*f.bold, a.x, y, r.freq); c.text(*f.body, x2 + 3, y, "MHz");
  snprintf(t, sizeof(t), "BW %s", r.bw); textR(c, *f.body, a.x + a.w, y, t); y += P;
  snprintf(t, sizeof(t), "SF %d  CR %d", r.sf, r.cr); c.text(*f.body, a.x, y, t);
  snprintf(t, sizeof(t), "%d dBm", r.txDbm); textR(c, *f.body, a.x + a.w, y, t); y += P;
  snprintf(t, sizeof(t), FM_T("Noise %d dBm"), r.noiseDbm); c.text(*f.body, a.x, y, t);
  if (r.offgrid) { snprintf(t, sizeof(t), FM_T("Skip %u"), (unsigned)r.relaySkipped); textR(c, *f.body, a.x + a.w, y, t); }
}

// ---------------------------------------------------------------- GPS
struct FmGpsView {
  bool on, fix;
  int sats;
  const char* lat;   // "48.71234"
  const char* lon;
  const char* alt;   // "450 m"
};

FM_NOINLINE inline void fmDrawGps(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmGpsView& g) {
  using namespace fm;
  static const char* dash = "---";
  char t[48];
  if (!g.on) { fmDrawEmpty(c, f, a, fmIcon16_target, fmIcon8_target, FM_T("GPS is off")); return; }
  if (f.large) {
    const FmFont& cap = *f.cap;
    int y = a.y;
    gpsRing(c, a.x + 10, y + 10, 10, g.fix);
    c.text(*f.bold, a.x + 27, y + 2, g.fix ? FM_T("Position fixed") : FM_T("Searching..."));
    y += 28;
    c.text(cap, a.x, y, FM_T("Position")); y += 15;
    c.text(*f.title, a.x, y, g.fix ? g.lat : dash); y += 20;
    c.text(*f.title, a.x, y, g.fix ? g.lon : dash); y += 27;
    const int gap = 5, tw = (a.w - gap) / 2, th = 34;
    char s[8]; snprintf(s, sizeof(s), "%d", g.sats);
    const char* vals[2] = { g.fix ? s : dash, g.fix ? g.alt : dash };
    const char* labs[2] = { FM_T("satellites"), FM_T("altitude") };
    for (int i = 0; i < 2; i++) {
      int x = a.x + i * (tw + gap);
      rrect(c, x, y, tw, th);
      textCB(c, *f.bold, x, tw, y + 3, vals[i]);
      textCB(c, cap, x, tw, y + 17, labs[i]);
    }
    return;
  }
  const int P = f.pitch + 1; int y = a.y;
  gpsRing(c, a.x + 4, y + 5, 4, g.fix);
  c.text(*f.bold, a.x + 11, y, g.fix ? FM_T("Fixed") : FM_T("Searching..."));
  if (g.fix) snprintf(t, sizeof(t), FM_T("%d sat"), g.sats); else snprintf(t, sizeof(t), "%s", FM_T("--- sat"));
  textR(c, *f.body, a.x + a.w, y, t); y += P;
  if (g.fix) snprintf(t, sizeof(t), "%s  %s", g.lat, g.lon); else snprintf(t, sizeof(t), "%s", FM_T("Position ---"));
  textFit(c, *f.body, a.x, y, t, a.w); y += P;
  snprintf(t, sizeof(t), FM_T("Alt %s"), g.fix ? g.alt : dash);
  c.text(*f.body, a.x, y, t);
}

// ---------------------------------------------------------------- Repeater search
struct FmRepeaterRow { const char* name; float snrOut, snrIn; };

namespace fm {
FM_NOINLINE inline const char* snrTxt(char* out, size_t sz, float v) {
  int t = (int)(v * 10 + (v < 0 ? -0.5f : 0.5f));   // one decimal, rounded
  snprintf(out, sz, "%s%d.%d", t < 0 ? "-" : "", (t < 0 ? -t : t) / 10, (t < 0 ? -t : t) % 10);
  return out;
}
}  // namespace fm

// searched = false: no search yet
FM_NOINLINE inline void fmDrawRepeaters(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmRepeaterRow* list, int n, bool searched) {
  using namespace fm;
  char o[12], in[12], t[48];
  if (!searched) { fmDrawEmpty(c, f, a, fmIcon16_rss, fmIcon8_rss, FM_T("No search yet")); return; }
  if (n <= 0) { fmDrawEmpty(c, f, a, fmIcon16_rss, fmIcon8_rss, FM_T("No repeater answered")); return; }
  if (f.large) {
    const int rh = 36; int y = a.y;
    for (int i = 0; i < n && y + 32 <= a.b; i++, y += rh) {
      const FmRepeaterRow& r = list[i];
      bars(c, a.x, y + 13, snrBars(r.snrIn < r.snrOut ? r.snrIn : r.snrOut), true);
      textFit(c, *f.bold, a.x + 22, y + 1, r.name, a.w - 22);
      snrTxt(o, sizeof(o), r.snrOut); snrTxt(in, sizeof(in), r.snrIn);
      snprintf(t, sizeof(t), FM_T("SNR out %s \xC2\xB7 in %s"), o, in);
      if (FmCanvas::textWidth(*f.cap, t) > a.w - 22) snprintf(t, sizeof(t), FM_T("out %s \xC2\xB7 in %s"), o, in);
      textFit(c, *f.cap, a.x + 22, y + 17, t, a.w - 22);
      if (i < n - 1 && y + rh + 32 <= a.b) dots(c, a.x + 22, y + rh - 1, a.w - 22);
    }
    return;
  }
  const int P = f.pitch + 1; int y = a.y;
  for (int i = 0; i < n; i++) {
    if (y + f.body->lineHeight() - 3 > a.b) break;
    const FmRepeaterRow& r = list[i];
    snprintf(t, sizeof(t), "%s>%s", snrTxt(o, sizeof(o), r.snrOut), snrTxt(in, sizeof(in), r.snrIn));
    int vw = FmCanvas::textWidth(*f.body, t);
    bars(c, a.x, y + 8, snrBars(r.snrIn < r.snrOut ? r.snrIn : r.snrOut), false);
    textFit(c, *f.body, a.x + 13, y, r.name, a.w - 13 - vw - 4);
    textR(c, *f.body, a.x + a.w, y, t);
    y += P;
  }
}

// ---------------------------------------------------------------- SOS page
FM_NOINLINE inline void fmDrawSosPage(FmCanvas& c, const FmFonts& f, const FmArea& a) {
  using namespace fm;
  int cx = a.x + a.w / 2;
  if (f.large) {
    warnIcon(c, cx - 28, a.y + 6, 56);
    textCB(c, *f.big, a.x, a.w, a.y + 68, "SOS");
    textCB(c, *f.cap, a.x, a.w, a.y + 108, FM_T("Emergency call to the"));
    textCB(c, *f.cap, a.x, a.w, a.y + 122, FM_T("SOS channel"));
  } else {
    int cy = (a.y + a.b + 1) / 2;
    warnIcon(c, 30, cy - 9, 18);
    c.text(*f.big, 54, cy - f.big->lineHeight() / 2, "SOS");
  }
}

// SOS send flow (2 steps like SOSSendScreen)
FM_NOINLINE inline void fmDrawSosSend(FmCanvas& c, const FmFonts& f, const FmArea& a, bool confirm, bool ownFix) {
  using namespace fm;
  int cx = a.x + a.w / 2, cy = (a.y + a.b + 1) / 2;
  if (f.large) {
    warnIcon(c, cx - 24, a.y + 4, 48);
    if (!confirm) {
      textCB(c, *f.bold, a.x, a.w, a.y + 62, FM_T("Emergency call"));
      textCB(c, *f.cap, a.x, a.w, a.y + 82, ownFix ? FM_T("with your position") : FM_T("no GPS fix: without position"));
      textCB(c, *f.cap, a.x, a.w, a.y + 96, FM_T("and battery level"));
    } else {
      textCB(c, *f.big, a.x, a.w, a.y + 58, FM_T("Sure?"));
      textCB(c, *f.cap, a.x, a.w, a.y + 96, FM_T("Everyone in the SOS channel"));
      textCB(c, *f.cap, a.x, a.w, a.y + 110, FM_T("will be alarmed."));
    }
    return;
  }
  warnIcon(c, a.x + 2, cy - 9, 16);
  if (!confirm) {
    c.text(*f.bold, a.x + 24, cy - 11, FM_T("Emergency call"));
    c.text(*f.body, a.x + 24, cy - 1, ownFix ? FM_T("with position") : FM_T("no GPS fix"));
  } else c.text(*f.big, a.x + 24, cy - 9, FM_T("Sure?"));
}

// Incoming SOS: whole screen inverted. where = distance (own fresh fix), coordinates, or "no position".
FM_NOINLINE inline void fmDrawSosAlarm(FmCanvas& c, const FmFonts& f, const char* name, const char* where, int battPct, bool whereBig, bool joystick) {
  using namespace fm;
  const int W = c.width();
  char b[24], t[64];
  c.clear(true);
  if (f.large) {
    warnIcon(c, W / 2 - 24, 14, 48, false);
    textC(c, *f.big, W / 2, 66, "SOS", false);
    const FmFont& nf = FmCanvas::textWidth(*f.title, name) <= W - 12 ? *f.title : *f.bold;
    textC(c, nf, W / 2, 106, fmFit(t, sizeof(t), nf, name, W - 12), false);
    const FmFont& wf = whereBig ? *f.title : *f.body;
    textC(c, wf, W / 2, 128, fmFit(t, sizeof(t), wf, where, W - 12), false);
    if (battPct >= 0) { snprintf(b, sizeof(b), FM_T("battery %d%%"), battPct); textC(c, *f.small, W / 2, 150, b, false); }
    const char* key = joystick ? FM_T("OK") : FM_T("HOLD");
    int hw = FmCanvas::textWidth(fmHelvB10, key) + 8, tw = FmCanvas::textWidth(*f.small, FM_T("dismiss"));
    int x0 = (W - hw - 5 - tw) / 2;
    rfill(c, x0, 176, hw, 15, false); c.text(fmHelvB10, x0 + 4, 177, key, true);
    c.text(*f.small, x0 + hw + 5, 176, FM_T("dismiss"), false);
    return;
  }
  warnIcon(c, 3, 4, 16, false);
  c.text(*f.big, 24, 2, "SOS", false);
  b[0] = 0;
  if (battPct >= 0) snprintf(b, sizeof(b), FM_T("bat %d%%"), battPct);
  textFit(c, *f.bold, 3, 22, name, W - 9 - FmCanvas::textWidth(*f.body, b), false);
  if (b[0]) textR(c, *f.body, W - 3, 22, b, false);
  textFit(c, *f.body, 3, 34, where, W - 6, false);
  c.text(*f.body, 3, 52, joystick ? FM_T("OK: dismiss") : FM_T("HOLD: dismiss"), false);
}

// ---------------------------------------------------------------- menus
enum FmMenuKind : uint8_t { FM_MENU_PLAIN, FM_MENU_COUNT, FM_MENU_TOGGLE, FM_MENU_VALUE };
struct FmMenuItem {
  const char* text;
  const FmIcon* icon16;
  const FmIcon* icon8;
  FmMenuKind kind;
  int count;
  bool on;
  const char* value;   // FM_MENU_VALUE: short text on the right ("EN")
};

FM_NOINLINE inline void fmDrawMenu(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmMenuItem* items, int n, int sel) {
  using namespace fm;
  const bool big = f.large;
  const int mh = big ? 28 : f.pitch + 1;
  int y = a.y + (big ? 0 : 1);
  int vis = (a.b - a.y + 2) / mh; if (vis < 1) vis = 1;
  int first = sel - vis + 1; if (first < 0) first = 0;
  if (first > n - vis) first = n - vis > 0 ? n - vis : 0;
  char cnt[8];
  for (int i = first; i < n && i < first + vis; i++, y += mh) {
    const FmMenuItem& it = items[i];
    bool s = i == sel, v = !s;
    if (s) rfill(c, a.x - 2, y - 1, a.w + 4, mh - (big ? 2 : 0));
    if (it.kind == FM_MENU_COUNT) fmCount99(cnt, sizeof(cnt), it.count);
    if (big) {
      int cy = y + (mh - 2) / 2 - 1;
      if (it.icon16) c.icon(a.x + 3, cy - 8, *it.icon16, v);
      int right = a.x + a.w;
      if (it.kind == FM_MENU_COUNT) {
        int w = FmCanvas::textWidth(fmHelvB10, cnt) + 10; if (w < 18) w = 18;
        int bx = a.x + a.w - 3 - w;
        rfill(c, bx, cy - 7, w, 15, v); textCB(c, fmHelvB10, bx, w, cy - 6, cnt, s);
        right = bx;
      }
      if (it.kind == FM_MENU_TOGGLE) { toggleSw(c, a.x + a.w - 31, cy - 6, 28, 14, it.on, v); right = a.x + a.w - 31; }
      if (it.kind == FM_MENU_VALUE && it.value) { right = textR(c, *f.bold, a.x + a.w - 3, cy - 8, it.value, v) - FmCanvas::textWidth(*f.bold, it.value); }
      textFit(c, *f.body, a.x + 26, cy - 8, fmTr(it.text), right - a.x - 26 - 4, v);
    } else {
      int ty = y - 1, right = a.x + a.w;
      if (it.icon8) c.icon(a.x + 1, ty + 2, *it.icon8, v);
      if (it.kind == FM_MENU_COUNT) { textR(c, *f.bold, a.x + a.w - 2, ty, cnt, v); right = a.x + a.w - 2 - FmCanvas::textWidth(*f.bold, cnt); }
      if (it.kind == FM_MENU_TOGGLE) { toggleSw(c, a.x + a.w - 17, ty + 2, 15, 8, it.on, v); right = a.x + a.w - 17; }
      if (it.kind == FM_MENU_VALUE && it.value) { textR(c, *f.bold, a.x + a.w - 2, ty, it.value, v); right = a.x + a.w - 2 - FmCanvas::textWidth(*f.bold, it.value); }
      textFit(c, *f.body, a.x + 12, ty, fmTr(it.text), right - a.x - 12 - 3, v);
    }
  }
}

// ---------------------------------------------------------------- message view / popup
struct FmMsgView {
  const char* from;
  bool fav;
  uint32_t age;
  int idx, total;      // total = 0: no position counter (popup)
  const char* text;
};

// Returns the maximum scroll offset (lines); 'scroll' is clamped by the caller with it.
FM_NOINLINE inline int fmDrawMessage(FmCanvas& c, const FmFonts& f, const FmArea& a, const FmMsgView& m, int scroll) {
  using namespace fm;
  const bool big = f.large;
  const int P = f.pitch;
  int y = a.y;
  char age[16], cnt[8], meta[40];
  if (m.fav) c.icon(a.x, y + (big ? 3 : 1), fmIcon8_star);
  int nx = a.x + (m.fav ? (big ? 12 : 10) : 0);
  fmAgeShort(age, sizeof(age), m.age);
  if (m.total > 0) {
    fmCount99(cnt, sizeof(cnt), m.total);
    snprintf(meta, sizeof(meta), big ? "%s ago  %d/%s" : "%s  %d/%s", age, m.idx + 1, cnt);
  } else snprintf(meta, sizeof(meta), big ? FM_T("%s ago") : "%s", age);
  textFit(c, *f.bold, nx, y, m.from, a.x + a.w - nx - FmCanvas::textWidth(*f.small, meta) - 4);
  textR(c, *f.small, a.x + a.w, y + (big ? 1 : 0), meta);
  y += big ? P + 3 : P;
  static FmLine lines[24];
  if (big) {   // message in a plain box (same rounded frame as the tiles)
    y += 3;
    const int bx = a.x, bw = a.w, pad = 6, lp = P - 1;
    int nl = fmWrap(*f.body, m.text, bw - 2 * pad - 3, lines, 24);
    int fitN = (a.b - y - 2 * pad + 4) / lp; if (fitN < 1) fitN = 1;
    int maxS = nl - fitN > 0 ? nl - fitN : 0;
    if (scroll > maxS) scroll = maxS;
    if (scroll < 0) scroll = 0;
    int shown = nl - scroll < fitN ? nl - scroll : fitN;
    int bh = shown * lp + 2 * pad - 2;
    rrect(c, bx, y, bw, bh);
    int ty = y + pad - 2;
    for (int i = 0; i < shown; i++, ty += lp) textN(c, *f.body, bx + pad, ty, m.text + lines[scroll + i].start, lines[scroll + i].len);
    if (maxS > 0) {
      int h = bh - 8, th = (h * fitN + nl / 2) / nl; if (th < 4) th = 4;
      c.fill(bx + bw - 4, y + 4 + ((h - th) * scroll + maxS / 2) / maxS, 2, th);
    }
    return maxS;
  }
  int nl = fmWrap(*f.body, m.text, a.w - 3, lines, 24);
  int fitN = (a.b - y + 2) / P; if (fitN < 1) fitN = 1;
  int maxS = nl - fitN > 0 ? nl - fitN : 0;
  if (scroll > maxS) scroll = maxS;
  if (scroll < 0) scroll = 0;
  int y0 = y;
  for (int i = scroll; i < nl && i < scroll + fitN; i++, y += P) textN(c, *f.body, a.x, y, m.text + lines[i].start, lines[i].len);
  if (maxS > 0) {
    int h = a.b - y0, th = (h * fitN + nl / 2) / nl; if (th < 4) th = 4;
    c.fill(a.x + a.w - 1, y0 + ((h - th) * scroll + maxS / 2) / maxS, 2, th);
  }
  return maxS;
}

// ---------------------------------------------------------------- L1: channel select and keyboard
FM_NOINLINE inline void fmDrawChannelSelect(FmCanvas& c, const FmFonts& f, const FmArea& a, const char* const* names, int n, int sel) {
  using namespace fm;
  const int mh = f.pitch + 1;
  int vis = (a.b - a.y + 2) / mh; if (vis < 1) vis = 1;
  int first = sel - vis + 1; if (first < 0) first = 0;
  int y = a.y + 1;
  for (int i = first; i < n && i < first + vis; i++, y += mh) {
    bool s = i == sel, v = !s;
    if (s) rfill(c, a.x - 2, y - 1, a.w + 4, mh);
    c.icon(a.x + 1, y + 1, fmIcon8_comment_square, v);
    textFit(c, *f.body, a.x + 12, y - 1, names[i], a.w - 14, v);
  }
}

// rows: '_' = space, '<' = delete, '~' = send (as MsgComposeScreen)
FM_NOINLINE inline void fmDrawKeyboard(FmCanvas& c, const FmFonts& f, const FmArea& a, const char* const* rows, int nRows,
                           int kr, int kc, const char* draft, int maxLen) {
  using namespace fm;
  char cnt[12], ch[2] = { 0, 0 };
  snprintf(cnt, sizeof(cnt), "%d/%d", (int)strlen(draft), maxLen);
  int ty = a.y - 2;
  char b[48];
  // show the end of the draft when it is too long
  const char* shown = draft;
  int maxw = a.w - FmCanvas::textWidth(*f.body, cnt) - 8;
  while (*shown && FmCanvas::textWidth(*f.body, shown) > maxw) shown++;
  strncpy(b, shown, sizeof(b) - 1); b[sizeof(b) - 1] = 0;
  int tx = c.text(*f.body, a.x, ty, b);
  c.fill(tx + 1, ty + 2, 1, 8);   // cursor
  textR(c, *f.body, a.x + a.w, ty, cnt);
  const int rp = 10;
  int ky = c.height() - nRows * rp;
  for (int r = 0; r < nRows; r++, ky += rp) {
    int len = (int)strlen(rows[r]), cw = a.w / len;
    for (int k = 0; k < len; k++) {
      int x = a.x + k * cw;
      bool s = r == kr && k == kc, v = !s;
      char key = rows[r][k];
      if (s) rfill(c, x, ky, cw, rp);
      if (key == '_') c.fill(x + 2, ky + 7, cw - 4, 1, v);
      else if (key == '~') c.icon(x + cw / 2 - 4, ky + 1, fmIcon8_check, v);
      else { ch[0] = key; textCB(c, *f.body, x, cw, ky - 1, ch, v); }
    }
  }
}

// ---------------------------------------------------------------- FieldMesh repeater (Station G2)
// Same information as before (simple_repeater/FieldMeshUI.cpp), laid out with the shared frame:
// radio lines like the L1 Radio page, on/off as the menu switch.
enum FmRepPage : uint8_t { FM_REP_STATUS, FM_REP_OFFGRID, FM_REP_ROOM, FM_REP_RESET, FM_REP_WIFI, FM_REP_POWER, FM_REP_COUNT };

struct FmRepView {
  const char* freq;      // active frequency "869.618" (Off-Grid page: "869.4625")
  const char* bw;
  int sf, cr;
  bool offgrid;
  const char* region;    // Off-Grid region label ("EU")
  bool room;
  const char* roomName;
  int clients, posts;
  bool wifi;
  const char* ssid;
  int phones;
  bool resetArmed;       // room reset: first hold done, second hold within 5 s resets
};

namespace fm {
FM_NOINLINE inline int repSwitch(FmCanvas& c, const FmFonts& f, const FmArea& a, int y, bool on, const char* detail) {
  toggleSw(c, a.x, y + 1, 17, 9, on);
  int x2 = c.text(*f.bold, a.x + 21, y, on ? FM_T("On") : FM_T("Off"));
  if (detail && detail[0]) textFit(c, *f.body, x2 + 5, y, detail, a.x + a.w - x2 - 5);
  return y + f.pitch + 2;
}
}  // namespace fm

FM_NOINLINE inline void fmDrawRepeaterPage(FmCanvas& c, const FmFonts& f, const FmArea& a, uint8_t page, const FmRepView& v) {
  using namespace fm;
  const int P = f.pitch + 1;
  int y = a.y;
  char t[48];
  switch (page) {
    case FM_REP_STATUS: {
      int x2 = c.text(*f.bold, a.x, y, v.freq); c.text(*f.body, x2 + 3, y, "MHz");
      textR(c, *f.body, a.x + a.w, y, v.offgrid ? FM_T("Off-Grid") : FM_T("Normal")); y += P;
      snprintf(t, sizeof(t), "SF %d  CR %d", v.sf, v.cr); c.text(*f.body, a.x, y, t);
      snprintf(t, sizeof(t), "BW %s", v.bw); textR(c, *f.body, a.x + a.w, y, t);
      break;
    }
    case FM_REP_OFFGRID:
      y = repSwitch(c, f, a, y, v.offgrid, nullptr);
      if (v.offgrid) snprintf(t, sizeof(t), "%s %s MHz", v.region, v.freq); else snprintf(t, sizeof(t), FM_T("now %s MHz"), v.freq);
      c.text(*f.body, a.x, y, t);
      break;
    case FM_REP_ROOM:
      y = repSwitch(c, f, a, y, v.room, nullptr);
      if (v.room) {
        textFit(c, *f.body, a.x, y, v.roomName, a.w); y += P;
        snprintf(t, sizeof(t), FM_T("%d clients"), v.clients); c.text(*f.body, a.x, y, t);
        snprintf(t, sizeof(t), FM_T("%d posts"), v.posts); textR(c, *f.body, a.x + a.w, y, t);
      }
      break;
    case FM_REP_RESET:
      if (v.resetArmed) {   // second hold within 5 s: make it unmistakable
        rfill(c, a.x, y - 1, a.w, a.b - a.y + 3);
        warnIcon(c, a.x + 3, y + 3, 16, false);
        c.text(*f.bold, a.x + 24, y + 1, FM_T("Hold again"), false);
        c.text(*f.body, a.x + 24, y + 12, FM_T("to RESET the room"), false);
      } else {
        c.icon(a.x, y + 2, fmIcon8_trash);
        c.text(*f.body, a.x + 11, y, FM_T("Deletes posts, users")); y += P;
        c.text(*f.body, a.x + 11, y, FM_T("and password.")); y += P;
        c.text(*f.body, a.x + 11, y, FM_T("The name stays."));
      }
      break;
    case FM_REP_WIFI:
      y = repSwitch(c, f, a, y, v.wifi, v.wifi ? "" : FM_T("dashboard off"));
      if (v.wifi) {
        textFit(c, *f.body, a.x, y, v.ssid, a.w); y += P;
        c.text(*f.body, a.x, y, "192.168.4.1");
        snprintf(t, sizeof(t), FM_T("%d %s"), v.phones, v.phones == 1 ? FM_T("phone") : FM_T("phones")); textR(c, *f.body, a.x + a.w, y, t);
      }
      break;
    case FM_REP_POWER: {
      int cy = (a.y + a.b + 1) / 2;
      c.icon(a.x + 2, cy - 8, fmIcon16_fm_power);
      c.text(*f.bold, a.x + 24, cy - 10, FM_T("Turn off"));
      c.text(*f.body, a.x + 24, cy, FM_T("the repeater"));
      break;
    }
  }
}
