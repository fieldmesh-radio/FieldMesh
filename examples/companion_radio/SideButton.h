#pragma once

#include <stdint.h>
#include <stdio.h>

// FieldMesh 2.5: presets for the light button (side button) of the ThinkNode M1 and T-Echo.
// Each preset gives one action to a short press and one to a long press. Double click (full
// e-ink refresh) and triple click (screen off) stay the same in every preset.
// Stored in "fm": "side_btn" (preset index) and "side_hold" (long press time in ms).
// The light time after a press is upstream's ui.backlight_delay ("bl_dly"), not a new setting.
// Header-only, so the native tests can check it without the UI.

enum FmSideAction : uint8_t {
  FM_SIDE_LIGHT,    // light on while held, then for ui.backlight_delay seconds (upstream behaviour)
  FM_SIDE_STEADY,   // "Lock": light on until the next such press (not saved: off again after a reboot)
  FM_SIDE_BACK,     // same as a double click on the main button (KEY_PREV)
};

struct FmSidePreset {
  FmSideAction press;
  FmSideAction hold;
  const char* label;
};

// The stored value is the index: append new presets at the end, never reorder.
// Index 0 is the default and must stay upstream's behaviour (any press = light).
static const FmSidePreset FM_SIDE_PRESETS[] = {
  { FM_SIDE_LIGHT,  FM_SIDE_LIGHT,  "Light" },
  { FM_SIDE_LIGHT,  FM_SIDE_STEADY, "Light/Lock" },
  { FM_SIDE_BACK,   FM_SIDE_STEADY, "Back/Lock" },
  { FM_SIDE_STEADY, FM_SIDE_STEADY, "Lock" },
};
#define FM_SIDE_PRESET_COUNT ((uint8_t)(sizeof(FM_SIDE_PRESETS) / sizeof(FM_SIDE_PRESETS[0])))

// an unknown index (prefs written by a newer version, edited JSON) falls back to the default
static inline const FmSidePreset& fmSidePreset(uint8_t i) {
  return FM_SIDE_PRESETS[i < FM_SIDE_PRESET_COUNT ? i : 0];
}

// true if pressing the button lights the screen at once (one of the two actions is "Light")
static inline bool fmSidePresetLightsOnPress(uint8_t i) {
  const FmSidePreset& p = fmSidePreset(i);
  return p.press == FM_SIDE_LIGHT || p.hold == FM_SIDE_LIGHT;
}

static inline uint8_t fmNextSidePreset(uint8_t i) {
  return (uint8_t)((i + 1) % FM_SIDE_PRESET_COUNT);
}

// Long press times offered in the menu. 1000 ms is what the variants' target.cpp uses for the
// button today, so it is the default.
static const uint16_t FM_SIDE_HOLD_MS[] = { 500, 750, 1000, 1500 };
#define FM_SIDE_HOLD_COUNT ((int)(sizeof(FM_SIDE_HOLD_MS) / sizeof(FM_SIDE_HOLD_MS[0])))
#define FM_SIDE_HOLD_DEFAULT 1000

// a value that is not in the list (edited JSON) is used as the default, so a typo cannot make the
// long press fire at once or never
static inline uint16_t fmSideHoldMs(uint16_t ms) {
  for (int i = 0; i < FM_SIDE_HOLD_COUNT; i++) {
    if (FM_SIDE_HOLD_MS[i] == ms) return ms;
  }
  return FM_SIDE_HOLD_DEFAULT;
}

static inline uint16_t fmNextSideHoldMs(uint16_t ms) {
  for (int i = 0; i < FM_SIDE_HOLD_COUNT; i++) {
    if (FM_SIDE_HOLD_MS[i] == ms) return FM_SIDE_HOLD_MS[(i + 1) % FM_SIDE_HOLD_COUNT];
  }
  return FM_SIDE_HOLD_MS[0];
}

// "0.5 s", "0.75 s", "1 s", "1.5 s" (integer maths: no float printf needed)
static inline void fmFormatSideHold(char* out, size_t sz, uint16_t ms) {
  unsigned whole = ms / 1000, frac = ms % 1000;
  if (frac == 0) snprintf(out, sz, "%u s", whole);
  else if (frac % 100 == 0) snprintf(out, sz, "%u.%u s", whole, frac / 100);
  else snprintf(out, sz, "%u.%02u s", whole, frac / 10);
}

// Light times offered in the menu, in seconds (ui.backlight_delay). 0 = off as soon as the button
// is released. The CLI also allows -1 (always on) and -2 (always off); the menu shows them but does
// not offer them, and the next press of the menu entry starts the list again.
static const int32_t FM_LIGHT_DELAYS[] = { 0, 3, 5, 10, 30 };
#define FM_LIGHT_DELAY_COUNT ((int)(sizeof(FM_LIGHT_DELAYS) / sizeof(FM_LIGHT_DELAYS[0])))

static inline int32_t fmNextLightDelay(int32_t s) {
  for (int i = 0; i < FM_LIGHT_DELAY_COUNT; i++) {
    if (FM_LIGHT_DELAYS[i] == s) return FM_LIGHT_DELAYS[(i + 1) % FM_LIGHT_DELAY_COUNT];
  }
  return FM_LIGHT_DELAYS[0];
}

static inline void fmFormatLightDelay(char* out, size_t sz, int32_t s) {
  if (s == -1) snprintf(out, sz, "on");
  else if (s < -1) snprintf(out, sz, "off");
  else snprintf(out, sz, "%ld s", (long)s);
}
