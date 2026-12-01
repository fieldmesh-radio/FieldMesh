#pragma once

// FieldMesh: text rules for channel messages, shared by the companion and the FieldMesh
// repeater. Header-only without dependencies so the native unit tests can use it.

#include <ctype.h>
#include <string.h>

// Channel message text is "<sender name>: <message>".
// Sender = everything before the first ": " - never split on " | ", it can be part of a
// node name (e.g. "Alice | Region: Hello" -> "Alice | Region").
// Returns false (out_name untouched) when there is no ": ", the name is empty or it does
// not fit into max_len (incl. terminating zero).
static inline bool fmExtractSenderName(const char* text, char* out_name, int max_len) {
  if (text == NULL) return false;
  const char* colon = strstr(text, ": ");
  if (colon != NULL) {
    int len = (int)(colon - text);
    if (len > 0 && len < max_len) {
      strncpy(out_name, text, len);
      out_name[len] = 0;
      return true;
    }
  }
  return false;  // format not recognised
}

// SOS channel: the channel name contains "sos", case-insensitive ("SOS", "#sos", "TeamSOS").
static inline bool fmIsSosChannelName(const char* name) {
  if (name == NULL) return false;
  for (const char* p = name; p[0] && p[1] && p[2]; p++) {
    if (tolower(p[0]) == 's' && tolower(p[1]) == 'o' && tolower(p[2]) == 's') return true;
  }
  return false;
}

// Received SOS text "<name>: !SOS 48.7123,9.0012 bat64%" (sendSOS() format; "!SOS no GPS" without a
// position, " batNN%" only when the battery is known). Fills what is there:
//  name   = sender name (text before ": ", empty if none)
//  hasPos = position found, lat/lon in degrees
//  batt   = battery percent, -1 if missing
struct FmSosInfo {
  char name[33];
  bool hasPos;
  double lat, lon;
  int batt;
};

static inline double fmParseDecimal(const char*& p, bool& ok) {
  ok = false;
  bool neg = false;
  if (*p == '-' || *p == '+') { neg = *p == '-'; p++; }
  double v = 0, scale = 1;
  bool frac = false;
  while (true) {
    if (*p >= '0' && *p <= '9') {
      ok = true;
      if (frac) { scale /= 10; v += (*p - '0') * scale; } else v = v * 10 + (*p - '0');
    } else if (*p == '.' && !frac) frac = true;
    else break;
    p++;
  }
  return neg ? -v : v;
}

static inline bool fmParseSosText(const char* text, FmSosInfo& out) {
  out.name[0] = 0; out.hasPos = false; out.lat = out.lon = 0; out.batt = -1;
  if (text == NULL) return false;
  const char* sos = strstr(text, "!SOS");
  if (sos == NULL) return false;
  if (!fmExtractSenderName(text, out.name, sizeof(out.name)) || strstr(text, ": ") > sos) out.name[0] = 0;
  const char* p = sos + 4;
  while (*p == ' ') p++;
  const char* q = p;
  bool ok1, ok2;
  double lat = fmParseDecimal(q, ok1);
  if (ok1 && *q == ',') {
    q++;
    while (*q == ' ') q++;
    double lon = fmParseDecimal(q, ok2);
    if (ok2 && lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180 && !(lat == 0 && lon == 0)) {
      out.hasPos = true; out.lat = lat; out.lon = lon;
    }
  }
  const char* b = strstr(p, "bat");
  if (b != NULL) {
    b += 3;
    while (*b == ' ') b++;   // "bat64%", also "bat 64%"
  }
  if (b != NULL && *b >= '0' && *b <= '9') {
    int v = 0;
    for (; *b >= '0' && *b <= '9' && v < 1000; b++) v = v * 10 + (*b - '0');
    if (*b == '%' && v <= 100) out.batt = v;
  }
  return true;
}
