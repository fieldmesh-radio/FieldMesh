#pragma once

#include <string.h>

// FieldMesh: the GPS duty cycle (GpsCycle.h) decides when the GPS runs. Upstream's GPS CLI
// (CommonGpsPrefs, MeshCore v1.19) has its own periodic mode, which would switch the GPS on and
// off behind GpsCycle's back. On the companion:
// - "gps once [-s]" wakes the GPS through GpsCycle for a fix (MyMesh::fmGpsOnce)
// - "gps period" / "gps firstfix" without a value describe the FieldMesh cycle
// - setting a period or first-fix limit is refused (GpsCycle adapts its timing itself)
// - everything else stays upstream: gps, gps on/off, gps fix, gps fix_stats, gps diag, gps sync
//   (gps on/off sets prefs.gps_enabled, which GpsCycle follows; gps sync only marks the next fix
//   for a clock sync)

#define FM_GPS_CLI_REFUSED_REPLY "> not used: FieldMesh GPS cycle (adaptive, fix every 2 min)"
#define FM_GPS_CLI_CYCLE_INFO    "> FieldMesh GPS cycle: fix every 2 min (1 min when fast)"

enum FmGpsCmd : unsigned char {
  FM_GPS_UPSTREAM = 0,   // let CommonGpsPrefs handle it
  FM_GPS_ONCE,           // fix now via GpsCycle
  FM_GPS_INFO,           // reply FM_GPS_CLI_CYCLE_INFO
  FM_GPS_REFUSED,        // reply FM_GPS_CLI_REFUSED_REPLY
};

// `command` with leading spaces already skipped
static inline FmGpsCmd fmGpsCommandKind(const char* command) {
  // the word itself, or followed by an argument
  auto is = [command](const char* w, bool* has_arg) {
    size_t n = strlen(w);
    if (strncmp(command, w, n) != 0 || (command[n] != 0 && command[n] != ' ')) return false;
    const char* a = command + n;
    while (*a == ' ') a++;
    *has_arg = (*a != 0);
    return true;
  };
  bool arg;
  if (is("gps once", &arg)) return FM_GPS_ONCE;
  if (is("gps period", &arg) || is("gps firstfix", &arg)) return arg ? FM_GPS_REFUSED : FM_GPS_INFO;
  return FM_GPS_UPSTREAM;
}
