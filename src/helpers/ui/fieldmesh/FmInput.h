#pragma once
// FieldMesh UI: key hints by meaning. Pages say what an action means, the input class of the board
// decides which key does it (one rule for all boards, PLAN_v2.4 "Tastenhinweise als Chips"):
//  - one button (M1, G2, T-Echo ...): press = next, HOLD = action, 2X = back
//  - joystick / 5-way (L1 ...):       OK = harmless action, HOLD OK = action with an effect on others
//                                      (advert, SOS, settings), BACK = back, down = next

#include <stdint.h>
#include "FmTr.h"

enum FmKey : uint8_t { FM_KEY_PRESS, FM_KEY_OK, FM_KEY_HOLD, FM_KEY_2X, FM_KEY_DOWN, FM_KEY_BACK };

enum FmInputClass : uint8_t { FM_INPUT_ONE_BUTTON, FM_INPUT_JOYSTICK };

struct FmHint {
  FmKey key;
  const char* text;
};

// chip label of a key
inline const char* fmKeyLabel(FmKey k) {
  switch (k) {
    case FM_KEY_PRESS: return FM_T("PRESS");
    case FM_KEY_OK:    return FM_T("OK");
    case FM_KEY_HOLD:  return FM_T("HOLD");
    case FM_KEY_2X:    return FM_T("2X");
    case FM_KEY_DOWN:  return "";   // drawn as a small triangle
    case FM_KEY_BACK:  return FM_T("BACK");
  }
  return "";
}

// key for a page action: 'safe' = only affects this device (open, toggle GPS, search)
inline FmKey fmActionKey(FmInputClass in, bool safe) {
  if (in == FM_INPUT_JOYSTICK) return safe ? FM_KEY_OK : FM_KEY_HOLD;
  return FM_KEY_HOLD;
}
inline FmKey fmNextKey(FmInputClass in) { return in == FM_INPUT_JOYSTICK ? FM_KEY_DOWN : FM_KEY_PRESS; }
inline FmKey fmBackKey(FmInputClass in) { return in == FM_INPUT_JOYSTICK ? FM_KEY_BACK : FM_KEY_2X; }
inline FmKey fmSelectKey(FmInputClass in) { return in == FM_INPUT_JOYSTICK ? FM_KEY_OK : FM_KEY_HOLD; }
