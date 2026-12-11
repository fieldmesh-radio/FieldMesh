#pragma once

// FieldMesh: retries for direct messages written on the device, the same way the MeshCore app
// sends them (the firmware itself sends a message only once; the app repeats it).
// Header-only, no dependencies: used by ui-new and meant to be taken over unchanged by the colour
// UI and HomeMesh. Unit tests: test/test_fieldmesh_dm.
//
// Rules (MeshCore FAQ 5.3, meshcore-open, Meck - see PLAN_v2.4.md):
//  - path known:   4 attempts direct, then reset the path and 1 attempt as flood (5 in total)
//  - path unknown: 3 attempts as flood
//  - every attempt with the same timestamp and the attempt counter + 1 (own ACK checksum)
//  - wait est_timeout (from sendMessage()) for the ACK before the next attempt; in Off-Grid longer,
//    because relays wait up to ~22 s each (RECHERCHE_Flooding_OffGrid.md, section 13)
//  - an ACK for any earlier attempt also counts as delivered
//
// Use:
//   r.start(pathKnown, now)
//   loop: switch (r.poll(now)) {
//     case FmDmRetry::RESET_PATH_AND_SEND: resetPathTo(contact);   // then like SEND
//     case FmDmRetry::SEND: rc = sendMessage(contact, r.timestamp, r.nextAttempt(), text, ack, timeout);
//                           rc ok ? r.sent(ack, timeout, rc == flood, offgrid, now) : r.sendFailed(now);
//     case FmDmRetry::FAILED_NOW: show "Not delivered"; ...
//   }
//   on every received ACK: if (r.onAck(crc)) show "Delivered"

#include <stdint.h>

#define FM_DM_DIRECT_TRIES        4       // with a known path, before the flood attempt
#define FM_DM_FLOOD_TRIES         3       // without a path
#define FM_DM_OFFGRID_EXTRA_MS    44000   // Off-Grid: 2 x late relay window at SNR +10 (~22 s each)
#define FM_DM_MARGIN_MS           1000    // a little air after est_timeout
#define FM_DM_RETRY_FAILED_MS     2000    // sendMessage() failed (no packet free): try again soon

struct FmDmRetry {
  enum State : uint8_t { IDLE, SENDING, DELIVERED, FAILED };
  enum Action : uint8_t { NONE, SEND, RESET_PATH_AND_SEND, FAILED_NOW };

  State state = IDLE;
  uint8_t attempts = 0;       // attempts sent so far (also counts a failed sendMessage())
  uint8_t total = 0;          // planned attempts
  bool directFirst = false;   // path was known at the start
  bool lastFlood = false;     // last attempt went out as flood
  uint32_t timestamp = 0;     // the same for every attempt (set by the caller before start())
  uint32_t acks[8] = { 0 };   // expected ACK of every attempt
  uint32_t due = 0;           // millis: next attempt
  bool waiting = false;

  static bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

  void start(bool pathKnown, uint32_t now) {
    state = SENDING;
    attempts = 0;
    directFirst = pathKnown;
    total = pathKnown ? FM_DM_DIRECT_TRIES + 1 : FM_DM_FLOOD_TRIES;
    lastFlood = !pathKnown;
    for (int i = 0; i < 8; i++) acks[i] = 0;
    due = now;
    waiting = false;
  }

  // attempt counter for the next sendMessage()
  uint8_t nextAttempt() const { return attempts; }

  Action poll(uint32_t now) {
    if (state != SENDING) return NONE;
    if (waiting && !reached(now, due)) return NONE;
    if (attempts >= total) { state = FAILED; return FAILED_NOW; }
    // last attempt after the direct ones: forget the path, so sendMessage() floods
    if (directFirst && attempts == FM_DM_DIRECT_TRIES) return RESET_PATH_AND_SEND;
    return SEND;
  }

  void sent(uint32_t ack, uint32_t estTimeout, bool flood, bool offgrid, uint32_t now) {
    if (attempts < 8) acks[attempts] = ack;
    attempts++;
    lastFlood = flood;
    due = now + estTimeout + FM_DM_MARGIN_MS + (offgrid ? FM_DM_OFFGRID_EXTRA_MS : 0);
    waiting = true;
  }

  void sendFailed(uint32_t now) {
    attempts++;
    due = now + FM_DM_RETRY_FAILED_MS;
    waiting = true;
  }

  // true when this ACK confirms the message (first time only)
  bool onAck(uint32_t ack) {
    if (state != SENDING || ack == 0) return false;
    for (int i = 0; i < attempts && i < 8; i++) {
      if (acks[i] == ack) { state = DELIVERED; return true; }
    }
    return false;
  }

  bool busy() const { return state == SENDING; }
};
