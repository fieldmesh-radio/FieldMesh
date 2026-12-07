#pragma once

#include <string.h>

// FieldMesh: the GPS duty cycle (GpsCycle.h) decides when the GPS runs. Upstream's GPS CLI
// (CommonGpsPrefs, MeshCore v1.19) can also run the GPS periodically or for a single fix, which
// would switch the GPS on and off behind GpsCycle's back. These commands are refused on the
// companion; reading commands (gps, gps fix, gps fix_stats, gps diag) and gps on/off stay as
// upstream (gps on/off sets prefs.gps_enabled, which GpsCycle follows).

#define FM_GPS_CLI_REFUSED_REPLY "> not used: FieldMesh GPS cycle"

// true if `command` (leading spaces already skipped) must not reach CommonGpsPrefs
static inline bool fmGpsCommandRefused(const char* command) {
  static const char* const refused[] = { "gps once", "gps period", "gps firstfix", "gps sync" };
  for (const char* r : refused) {
    size_t n = strlen(r);
    // the word itself, or followed by an argument
    if (strncmp(command, r, n) == 0 && (command[n] == 0 || command[n] == ' ')) return true;
  }
  return false;
}
