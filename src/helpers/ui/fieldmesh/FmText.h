#pragma once
// FieldMesh UI: text helpers (header-only, unit tested).
//  - display names: emoji/non-Latin-1 left out (E28), spaces tidied, emoji-only names -> key prefix
//  - fit with "...", word wrap at spaces (only overlong words are split)
//  - age texts "3m" / "3 min ago", counters "99+"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "FmCanvas.h"
#include "FmTr.h"

// Copy 'in' (UTF-8) to 'out' keeping only characters the fonts can draw (Latin-1), collapsing runs of
// spaces and trimming. If nothing is left and a key is given, the first 4 key bytes as 8 hex digits.
FM_NOINLINE inline void fmDisplayName(char* out, size_t outsz, const char* in, const uint8_t* key = nullptr) {
  size_t o = 0;
  bool space = true;   // drops leading spaces
  for (const char* p = in ? in : ""; *p && o + 3 < outsz; ) {
    const char* start = p;
    uint16_t cp = fmNextCodepoint(p);
    if (cp == 0xFFFF || cp > 255 || cp < 32 || (cp >= 127 && cp < 160)) continue;
    if (cp == ' ' || cp == 0xA0) {
      if (!space) { out[o++] = ' '; space = true; }
      continue;
    }
    space = false;
    size_t n = p - start;   // keep the original UTF-8 bytes
    if (o + n >= outsz) break;
    memcpy(out + o, start, n);
    o += n;
  }
  while (o > 0 && out[o - 1] == ' ') o--;
  out[o] = 0;
  if (o == 0 && key && outsz >= 9) snprintf(out, outsz, "%02x%02x%02x%02x", key[0], key[1], key[2], key[3]);
}

// Byte length of the longest prefix of 'utf8' (whole characters) that is at most maxw pixels wide.
FM_NOINLINE inline size_t fmPrefixFitting(const FmFont& f, const char* utf8, int maxw) {
  int w = 0;
  const char* p = utf8;
  while (*p) {
    const char* start = p;
    uint16_t cp = fmNextCodepoint(p);
    if (cp != 0xFFFF && cp <= 255) {
      int a = f.glyph(cp)->advance;
      if (w + a > maxw) return start - utf8;
      w += a;
    }
  }
  return p - utf8;
}

// 'in' shortened with "..." so that it fits into maxw pixels.
FM_NOINLINE inline const char* fmFit(char* out, size_t outsz, const FmFont& f, const char* in, int maxw) {
  if (FmCanvas::textWidth(f, in) <= maxw) {
    strncpy(out, in, outsz - 1); out[outsz - 1] = 0;
    return out;
  }
  int ell = FmCanvas::textWidth(f, "...");
  size_t n = maxw > ell ? fmPrefixFitting(f, in, maxw - ell) : 0;
  if (n > outsz - 4) n = outsz - 4;
  while (n > 0 && in[n - 1] == ' ') n--;
  memcpy(out, in, n);
  strcpy(out + n, "...");
  return out;
}

struct FmLine { uint16_t start, len; };

// Word wrap: breaks at spaces; a word longer than a whole line is split. Returns the number of lines.
FM_NOINLINE inline int fmWrap(const FmFont& f, const char* s, int maxw, FmLine* lines, int maxLines) {
  int n = 0;
  size_t len = strlen(s), i = 0;
  while (i < len && n < maxLines) {
    while (i < len && s[i] == ' ') i++;
    if (i >= len) break;
    size_t lineStart = i, lastBreak = 0;
    bool haveBreak = false;
    int w = 0;
    size_t j = i;
    while (j < len) {
      const char* p = s + j;
      uint16_t cp = fmNextCodepoint(p);
      size_t next = p - s;
      int a = (cp != 0xFFFF && cp <= 255) ? f.glyph(cp)->advance : 0;
      if (cp == ' ') { lastBreak = j; haveBreak = true; }
      if (w + a > maxw && j > lineStart) {
        if (cp == ' ') { lastBreak = j; haveBreak = true; }
        break;
      }
      w += a;
      j = next;
    }
    size_t end;
    if (j >= len) end = len;
    else if (haveBreak) end = lastBreak;
    else end = j;   // overlong word: split
    size_t e = end;
    while (e > lineStart && s[e - 1] == ' ') e--;
    lines[n].start = (uint16_t)lineStart;
    lines[n].len = (uint16_t)(e - lineStart);
    n++;
    i = end;
  }
  return n;
}

// "59s", "3m", "2h", "5d" (as the firmware lists show it)
FM_NOINLINE inline const char* fmAgeShort(char* out, size_t outsz, uint32_t secs) {
  if (secs < 60) snprintf(out, outsz, FM_T("%us"), (unsigned)secs);
  else if (secs < 3600) snprintf(out, outsz, FM_T("%um"), (unsigned)(secs / 60));
  else if (secs < 86400) snprintf(out, outsz, FM_T("%uh"), (unsigned)(secs / 3600));
  else snprintf(out, outsz, FM_T("%ud"), (unsigned)(secs / 86400));
  return out;
}

// "59 s ago", "3 min ago", "2 h ago", "1 day ago", "5 days ago"
FM_NOINLINE inline const char* fmAgeLong(char* out, size_t outsz, uint32_t secs) {
  if (secs < 60) snprintf(out, outsz, FM_T("%u s ago"), (unsigned)secs);
  else if (secs < 3600) snprintf(out, outsz, FM_T("%u min ago"), (unsigned)(secs / 60));
  else if (secs < 86400) snprintf(out, outsz, FM_T("%u h ago"), (unsigned)(secs / 3600));
  else { unsigned d = secs / 86400; snprintf(out, outsz, FM_T("%u %s ago"), d, d == 1 ? FM_T("day") : FM_T("days")); }
  return out;
}

FM_NOINLINE inline const char* fmCount99(char* out, size_t outsz, int n) {
  if (n > 99) snprintf(out, outsz, "99+"); else snprintf(out, outsz, "%d", n < 0 ? 0 : n);
  return out;
}

// "direct", "1 hop", "3 hops", "" (unknown)
FM_NOINLINE inline const char* fmHops(char* out, size_t outsz, int hops) {
  if (hops < 0) out[0] = 0;
  else if (hops == 0) snprintf(out, outsz, "%s", FM_T("direct"));
  else snprintf(out, outsz, FM_T("%d %s"), hops, hops == 1 ? FM_T("hop") : FM_T("hops"));
  return out;
}

// distance in metres -> "115 m", "2.4 km", "187 km"
FM_NOINLINE inline const char* fmDistance(char* out, size_t outsz, uint32_t metres) {
  if (metres < 1000) snprintf(out, outsz, "%u m", (unsigned)metres);
  else if (metres < 100000) snprintf(out, outsz, "%u.%u km", (unsigned)(metres / 1000), (unsigned)((metres % 1000) / 100));
  else snprintf(out, outsz, "%u km", (unsigned)(metres / 1000));
  return out;
}
