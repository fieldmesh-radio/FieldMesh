// FieldMesh additions to MyMesh (companion radio).
//
// Same class as MyMesh.cpp, only a separate file: everything FieldMesh adds to MyMesh is
// implemented here, MyMesh.cpp only calls the fm*() hooks at a few places. Upstream never
// touches this file, so upstream syncs only have to check those hook lines
// (see UPSTREAM_SYNC.md).

#include "MyMesh.h"

#include <Arduino.h>
#include <Mesh.h>
#include "ChannelText.h"   // FieldMesh: sender name / SOS channel rules
#include "OffGrid.h"       // FieldMesh: off-grid frequency follows the region of the normal frequency
#include "FloodPolicy.h"   // FieldMesh: Off-Grid managed flooding
#include "FloodLog.h"      // FieldMesh: flooding diagnostics (only with -D FM_FLOOD_LOG=1)
#include "BlockList.h"     // FieldMesh: local block list

// Auto-advert interval: 5 minutes in milliseconds
// To change, adjust the 5 and recompile
#define AUTO_ADVERT_INTERVAL_MS  (5UL * 60UL * 1000UL)

// ── Channel messages ─────────────────────────────────────────────────────────

// ── Helper — extract sender name from channel message text ────────────────
// MeshCore format: "NodeName: text"
// Returns true if a name was found; out_name is filled in.
// Only ": " is used as separator — node names like "Alice | DE.BW" contain " | " as part of the name.
bool MyMesh::extractSenderName(const char* text, char* out_name, int max_len) {
  return fmExtractSenderName(text, out_name, max_len);   // ChannelText.h (unit-tested)
}

// Favourite check for channel messages.
// Extracts the sender name from the text and searches the contact list by name.
// Name collision (two contacts with the same name): the first match wins - accepted risk.
// IMPORTANT: ContactInfo declared static to avoid stack overflow.
// With MAX_CONTACTS=350 and a deep call stack (BaseChatMesh::loop), a local
// ContactInfo would overflow the nRF52840 stack and crash the BLE stack.
bool MyMesh::isSenderFavorite(const char* text) {
  char sender_name[33];
  if (!extractSenderName(text, sender_name, sizeof(sender_name))) {
    return false;
  }
  static ContactInfo contact;  // static: BSS segment, not on the stack
  // contacts[] starts with MAX_ANON_CONTACTS reserved anon slots (empty name -> skipped)
  for (uint32_t i = 0; i < MAX_CONTACTS + MAX_ANON_CONTACTS; i++) {
    if (!getContactByIdx(i, contact)) break;
    if (contact.name[0] == 0) continue;
    if (strcmp(contact.name, sender_name) == 0) {
      return (contact.flags & 0x01) != 0;
    }
  }
  return false;
}

// Send channel message from UI (without smartphone).
// Analogous to sendSOS() — wrapper so UITask stays free of getRTCClock() logic.
bool MyMesh::sendChannelMessage(uint8_t channel_idx, const char* text) {
  if (text == nullptr || text[0] == 0) return false;
  ChannelDetails ch;
  if (!getChannel(channel_idx, ch)) return false;
  // getCurrentTimeUnique() instead of getCurrentTime() - avoids replay-protection problems
  // for rapidly successive messages within the same second
  uint32_t ts = getRTCClock()->getCurrentTimeUnique();
  return sendGroupMessage(ts, ch.channel, _prefs.node_name, text, strlen(text));
}

// ── Off-Grid / SOS ───────────────────────────────────────────────────────────

// Off-grid mode: save normal parameters and switch to off-grid settings (or back)
// FieldMesh: off-grid frequency follows the region of the normal frequency (OffGrid.h)
void MyMesh::toggleOffGrid() {
  if (!_prefs.isRepeatEn()) {
    // enable Off-Grid: save the normal parameters
    _prefs.normal_freq = _prefs.freq;
    _prefs.normal_bw   = _prefs.bw;
    _prefs.normal_sf   = _prefs.sf;
    _prefs.normal_cr   = _prefs.cr;
    // set the Off-Grid parameters
    _prefs.freq = offGridFreqFor(_prefs.normal_freq);   // EU < 900 MHz <= US
    _prefs.bw   = OFFGRID_BW;
    _prefs.sf   = OFFGRID_SF;
    _prefs.cr   = OFFGRID_CR;
    _prefs.setRepeatEn(true);
  } else {
    // disable Off-Grid: restore the normal parameters
    // Fallback if normal_freq was never set (first use)
    if (_prefs.normal_freq > 0.0f) {
      _prefs.freq = _prefs.normal_freq;
      _prefs.bw   = _prefs.normal_bw;
      _prefs.sf   = _prefs.normal_sf;
      _prefs.cr   = _prefs.normal_cr;
    }
    _prefs.setRepeatEn(false);
  }
  fmOnNetworkChange();   // no SOS resend / queued relay into the other network
  radio_driver.setParams(_prefs.freq, _prefs.bw, _prefs.sf, _prefs.cr);  // wrapper method (radio_set_params() removed upstream)
  savePrefs();
  advert();  // RX restart via normal TX->RX cycle of the wrapper
}

// Radio settings from the app (CMD_SET_RADIO_PARAMS), called before they are applied.
// Units as the app sends them: freq in kHz, bw in Hz.
void MyMesh::fmOnAppRadioParams(uint32_t& freq, uint32_t& bw, uint8_t& sf, uint8_t& cr, bool repeat) {
  bool active = _prefs.isRepeatEn();
  if (!active && repeat) {
    // Off-Grid switched on from the app: keep the values in use now as the normal
    // parameters, so switching Off-Grid off on the device returns to them
    _prefs.normal_freq = _prefs.freq;
    _prefs.normal_bw   = _prefs.bw;
    _prefs.normal_sf   = _prefs.sf;
    _prefs.normal_cr   = _prefs.cr;
    return;   // saved together with the new values
  }
  bool same = offGridSameRadio(freq / 1000.0f, bw / 1000.0f, sf, cr,
                               _prefs.freq, _prefs.bw, _prefs.sf, _prefs.cr);
  if (offGridAppRestoresNormal(active, repeat, same, _prefs.normal_freq)) {
    freq = (uint32_t)lroundf(_prefs.normal_freq * 1000.0f);
    bw   = (uint32_t)lroundf(_prefs.normal_bw * 1000.0f);
    sf   = _prefs.normal_sf;
    cr   = _prefs.normal_cr;
  }
}

// send the SOS message to the SOS channel
// Searches for a channel named "SOS" and sends "!SOS <pos>" or "!SOS no GPS"
bool MyMesh::isSosChannel(const char* name) {
  // Case-insensitive: accept "SOS", "sos", "#sos" etc.
  return fmIsSosChannelName(name);   // ChannelText.h (unit-tested)
}

bool MyMesh::sendSOS() {
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    ChannelDetails ch;
    if (!getChannel(i, ch)) continue;
    if (!isSosChannel(ch.name)) continue;

    // build the message text
    char text[80];
    // FieldMesh: fresh fix (<= 2 min) from the GPS duty cycle
    bool has_pos = _gps_cycle.hasFreshFix();
    if (has_pos) {
      snprintf(text, sizeof(text), "!SOS %.4f,%.4f",
        _gps_cycle.latitude()  / 1000000.0,
        _gps_cycle.longitude() / 1000000.0);
    } else {
      strncpy(text, "!SOS no GPS", sizeof(text));
    }
    // FieldMesh: battery level, same scale as the battery icon of the UI
#ifndef BATT_MIN_MILLIVOLTS
  #define BATT_MIN_MILLIVOLTS 3000
#endif
#ifndef BATT_MAX_MILLIVOLTS
  #define BATT_MAX_MILLIVOLTS 4200
#endif
    int mv = board.getBattMilliVolts();
    if (mv > 0) {
      int pct = ((mv - BATT_MIN_MILLIVOLTS) * 100) / (BATT_MAX_MILLIVOLTS - BATT_MIN_MILLIVOLTS);
      if (pct < 0) pct = 0;
      if (pct > 100) pct = 100;
      size_t n = strlen(text);
      snprintf(&text[n], sizeof(text) - n, " bat%d%%", pct);
    }

    uint32_t ts = getRTCClock()->getCurrentTimeUnique();
    bool sent = sendGroupMessage(ts, ch.channel, _prefs.node_name, text, strlen(text));
    if (sent) {
      // FieldMesh: SOS switches the GPS on and leaves it on (position also helps later
      // telemetry requests). Tracking/GPS-Share stays as it is. ThinkNode M1: the hardware
      // switch keeps priority - the setting is stored, the GPS runs once the switch is on.
      if (!_prefs.gps_enabled && sensors.getSettingByKey("gps") != NULL) {
        _prefs.gps_enabled = 1;
        if (GpsCycle::hardwareSwitchOn()) sensors.setSettingValue("gps", "1");
        savePrefs();
      }
      _gps_cycle.onSosSent(has_pos);   // GPS on for 10 min, resend once with position
    }
    return sent;
  }
  return false;  // no SOS channel found
}

// ── Auto-advert / GPS sharing ────────────────────────────────────────────────

// begin(): restore auto-advert timer - active when GPS sharing was enabled
void MyMesh::fmBegin() {
  fmDiagLogCleanup(_store->getSecondaryFS());   // log files of diagnostic builds not in this one
#ifdef FM_FLOOD_LOG
  _fm_flog.begin(_store->getSecondaryFS(), true);   // diagnostic builds only (FloodLog.h), Off-Grid only
#endif
  FM_FLOOD_LOG_MODE(_prefs.isRepeatEn(), _prefs.freq, _prefs.bw, _prefs.sf);
  if (_prefs.advert_loc_policy == ADVERT_LOC_SHARE) {
    next_auto_advert = futureMillis(AUTO_ADVERT_INTERVAL_MS);
  }
}

// app switch "GPS in adverts": start or stop the timer right away
void MyMesh::fmUpdateAutoAdvertTimer() {
  if (_prefs.advert_loc_policy == ADVERT_LOC_SHARE) {
    // only start timer if not already running (no reset on phone connect)
    // first activation: send right away + start the timer
    if (next_auto_advert == 0) {
      advert();
      next_auto_advert = futureMillis(AUTO_ADVERT_INTERVAL_MS);
    }
  } else {
    next_auto_advert = 0;
  }
}

// Enable/disable GPS sharing and auto-advert together (called from UI button)
// only start timer if not already running (no reset on repeated toggle)
void MyMesh::setGPSAdvertEnabled(bool enabled) {
  _prefs.advert_loc_policy = enabled ? ADVERT_LOC_SHARE : ADVERT_LOC_NONE;
  fmUpdateAutoAdvertTimer();
  savePrefs();
}

// ── Adverts ──────────────────────────────────────────────────────────────────

// onDiscoveredContact(): advert_paths is always written (RECENT page);
// gps_timestamp + has_gps only updated when GPS was included in this advert (TRACKING page).
// GPS info comes from BaseChatMesh::lastAdvertHasLatLon()
void MyMesh::fmNoteAdvertGps(AdvertPath* p) {
  if (lastAdvertHasLatLon()) {
    p->has_gps = true;
    p->gps_timestamp = getRTCClock()->getCurrentTime(); // only when GPS present
  }
}

// advert(): only include GPS with a current fix - cached/stale coordinates are intentionally ignored
mesh::Packet* MyMesh::fmCreateSelfAdvert() {
  bool send_gps = false;
  if (_prefs.advert_loc_policy != ADVERT_LOC_NONE) {
    // FieldMesh: fresh fix (<= 2 min) from the GPS duty cycle
    send_gps = _gps_cycle.hasFreshFix();
  }
  if (send_gps) {
    return createSelfAdvert(_prefs.node_name, _gps_cycle.latitude() / 1000000.0, _gps_cycle.longitude() / 1000000.0);
  }
  return createSelfAdvert(_prefs.node_name);
}

void MyMesh::fmSendSelfAdvert(mesh::Packet* pkt) {
  if (_prefs.isRepeatEn()) {
    // Off-grid mode: flood advert so other M1s can relay it
    sendFlood(pkt, (uint32_t)0, _prefs.path_hash_mode + 1);
  } else {
    sendZeroHop(pkt);
  }
}

// ── Off-Grid managed flooding (FloodPolicy.h) ────────────────────────────────
// Only while Off-Grid (repeat on); normal operation keeps the upstream behaviour.

// A: wait up to 30 s for a free channel instead of transmitting over others after 4 s.
// The radio wrappers clear stuck preamble/header flags themselves (_preambleMillis / _maxPayloadMillis).
uint32_t MyMesh::getCADFailMaxDuration() const {
  if (_prefs.isRepeatEn()) return FM_FLOOD_CAD_MAX_MS;
  return mesh::Mesh::getCADFailMaxDuration();
}

// B: relay delay like a Meshtastic client - weak signal relays early, strong signal waits longer.
uint32_t MyMesh::fmRelayDelay(const mesh::Packet* packet) {
  uint32_t d = fmFloodRelayDelay(packet->getSNR(), fmFloodSlotMs(_prefs.sf, _prefs.bw), getRNG()->nextInt(0, 0x10000));
  FM_FLOOD_LOG_EV(Q, packet, d);
  return d;
}

// B: flood-routed direct messages / requests get more time for the reply
uint32_t MyMesh::fmFloodTimeoutExtra() const {
  if (!_prefs.isRepeatEn()) return 0;
  return fmFloodTimeoutExtraMs(fmFloodSlotMs(_prefs.sf, _prefs.bw));
}

// CLI "gps once [-s]" (upstream v1.19): a fix now. On FieldMesh the GPS cycle wakes the GPS for
// a minute and keeps searching afterwards like after any wake-up, until it has a fresh fix.
void MyMesh::fmGpsOnce(const char* command, char* reply) {
  LocationProvider* loc = sensors.getLocationProvider();
  if (loc == NULL) { strcpy(reply, "Error, gps provider not found"); return; }
  if (!GpsCycle::hardwareSwitchOn()) { strcpy(reply, "Error, gps hw switch off"); return; }
  if (!_prefs.gps_enabled) { strcpy(reply, "Error, gps is off (gps on)"); return; }
  if (strstr(command, " -s") != NULL) loc->syncTime();   // as upstream: also set the clock
  bool was_fresh = _gps_cycle.hasFreshFix();
  _gps_cycle.keepAwake(GpsCycle::KEEP_AWAKE_PAGE_MS);
  strcpy(reply, was_fresh ? "OK - gps already has a fix" : "OK - acquiring");
}

// own advert: position only with a fresh fix, flood in Off-Grid (upstream removed MyMesh::advert() in v1.19)
bool MyMesh::advert() {
  mesh::Packet* pkt = fmCreateSelfAdvert();
  if (pkt) {
    fmSendSelfAdvert(pkt);
    return true;
  }
  return false;
}

static int sort_by_recent(const void *a, const void *b) {
  return ((AdvertPath *) b)->recv_timestamp - ((AdvertPath *) a)->recv_timestamp;
}

// advert path table, newest first - used by the Heard page and the online counter
// (upstream removed MyMesh::getRecentlyHeard() in v1.19; its UI keeps its own list)
int MyMesh::getRecentlyHeard(AdvertPath dest[], int max_num) {
  if (max_num > ADVERT_PATH_TABLE_SIZE) max_num = ADVERT_PATH_TABLE_SIZE;
  qsort(advert_paths, ADVERT_PATH_TABLE_SIZE, sizeof(advert_paths[0]), sort_by_recent);
  for (int i = 0; i < max_num; i++) {
    dest[i] = advert_paths[i];
  }
  return max_num;
}

// C: someone else relayed this advert first -> drop our queued relay of it. Only adverts
// (they come again every few minutes); messages, SOS and ACKs are always relayed.
// Called from filterRecvFloodPacket(), i.e. before the duplicate check and before the
// next send attempt, so a relay that is still waiting for a free channel is caught too.
void MyMesh::fmFilterRelay(mesh::Packet* packet) {
  if (!fmFloodCancelOnDuplicate(packet->getPayloadType())) return;
  uint8_t hash[MAX_HASH_SIZE];
  packet->calculatePacketHash(hash);
  int i = fmFloodFindQueuedRelay(*_mgr, hash);
  if (i >= 0) {
    mesh::Packet* q = _mgr->removeOutboundByIdx(i);
    FM_FLOOD_LOG_EV(SKIP, q, 0);
    _mgr->free(q);
    _fm_relay_skipped++;
  }
}

// Network change (Off-Grid toggled, new radio parameters from the app): nothing heard in one
// network may be sent into the other one. Relays can wait up to ~22 s (+ busy channel) in
// Off-Grid. Own queued packets (path 0) stay.
void MyMesh::fmOnNetworkChange() {
  _gps_cycle.cancelSosResend();   // no SOS resend into the other network
  int n = fmFloodDropQueuedRelays(*_mgr);
  if (n > 0) MESH_DEBUG_PRINTLN("FieldMesh: network change, %d queued relays dropped", n);
  FM_FLOOD_LOG_EV(NET, NULL, n);
  FM_FLOOD_LOG_MODE(_prefs.isRepeatEn(), _prefs.freq, _prefs.bw, _prefs.sf);
}

#ifdef FM_FLOOD_LOG
// Diagnostic builds only: every received / sent packet (FloodLog.h)
void MyMesh::logRx(mesh::Packet* packet, int len, float score) { FM_FLOOD_LOG_EV(RX, packet, len); }
void MyMesh::logTx(mesh::Packet* packet, int len) { FM_FLOOD_LOG_EV(TX, packet, len); }
void MyMesh::logTxFail(mesh::Packet* packet, int len) { FM_FLOOD_LOG_EV(TXF, packet, len); }
#endif

// ── Loop: GPS cycle, tracking, auto-advert, clock jump ───────────────────────

void MyMesh::fmLoop() {
  // FieldMesh: GPS duty cycle
  uint8_t gps_ev = _gps_cycle.loop(sensors, _prefs);
  if (gps_ev & GpsCycle::EV_PREFS_CHANGED) savePrefs();
  if (gps_ev & GpsCycle::EV_SOS_RESEND) sendSOS();   // first SOS went out without position

  // FieldMesh: tracking (GPS sharing + GPS running) -> movement / heartbeat cadence,
  // otherwise the fixed auto-advert timer
  if (isAutoAdvertEnabled() && _gps_cycle.state() != GpsCycle::OFF) {
    if (!_tracking_active) { _track.reset(millis()); _tracking_active = true; }
    if (_track.poll(millis(), (gps_ev & GpsCycle::EV_FIX) != 0, _gps_cycle.latitude(),
                    _gps_cycle.longitude(), _gps_cycle.satellites(), _gps_cycle.hasFreshFix(),
                    _gps_cycle.isFast()) != TrackScheduler::NONE) {
      bool with_pos = _gps_cycle.hasFreshFix();   // advert() uses the same check
      advert();
      _track.sent(millis(), with_pos, _gps_cycle.latitude(), _gps_cycle.longitude());
    }
    if (next_auto_advert) next_auto_advert = futureMillis(AUTO_ADVERT_INTERVAL_MS);  // fallback restarts later
  } else {
    _tracking_active = false;
    // auto-advert timer: send 0-hop advert at configured interval
    if (next_auto_advert && millisHasNowPassed(next_auto_advert)) {
      advert();
      next_auto_advert = futureMillis(AUTO_ADVERT_INTERVAL_MS);  // schedule next
    }
  }

  checkClockJump();  // FieldMesh (issue #23)

#ifdef FM_FLOOD_LOG
  static unsigned long fm_log_mode_at = 0;   // MODE record every 10 min
  if (millis() - fm_log_mode_at >= 600000UL) {
    fm_log_mode_at = millis();
    FM_FLOOD_LOG_MODE(_prefs.isRepeatEn(), _prefs.freq, _prefs.bw, _prefs.sf);
  }
  _fm_flog.loop();
  _fm_flog.pollSerial(_prefs.node_name);   // "floodlog" / "floodlog clear" over USB
#endif
}

// FieldMesh (issue #23): detect RTC jumps and shift stored timestamps.
// Without a phone or GPS fix the RTC starts near epoch / at a stale value. When the app
// (CMD_SET_DEVICE_TIME) or GPS later corrects the clock, timestamps recorded before the
// correction would yield implausible relative times ("129h"). Instead of hooking every
// time source, compare the RTC against millis(): a deviation of more than
// CLOCK_JUMP_THRESHOLD_SECS is treated as a clock correction.
#define CLOCK_JUMP_THRESHOLD_SECS  60

void MyMesh::checkClockJump() {
  uint32_t now = getRTCClock()->getCurrentTime();
  unsigned long ms = millis();
  if (_clk_ref_ms == 0) {         // first call: anchor only
    _clk_ref_rtc = now;
    _clk_ref_ms = ms ? ms : 1;
    return;
  }
  unsigned long elapsed_ms = ms - _clk_ref_ms;
  int64_t expected = (int64_t)_clk_ref_rtc + (int64_t)(elapsed_ms / 1000);
  int64_t delta = (int64_t)now - expected;

  if (delta > CLOCK_JUMP_THRESHOLD_SECS || delta < -CLOCK_JUMP_THRESHOLD_SECS) {
    int32_t d = (int32_t)delta;
    for (int i = 0; i < ADVERT_PATH_TABLE_SIZE; i++) {
      auto p = &advert_paths[i];
      if (p->recv_timestamp) {
        int64_t v = (int64_t)p->recv_timestamp + d;
        p->recv_timestamp = (v > 1) ? (uint32_t)v : 1;
      }
      if (p->gps_timestamp) {
        int64_t v = (int64_t)p->gps_timestamp + d;
        p->gps_timestamp = (v > 1) ? (uint32_t)v : 1;
      }
    }
    if (_fm_ui) _fm_ui->onClockAdjusted(d);
    _clk_ref_rtc = now;
    _clk_ref_ms = ms;
  } else if (elapsed_ms >= 60000) {
    // re-anchor once a minute so slow drift never adds up to a false "jump"
    _clk_ref_rtc = now;
    _clk_ref_ms = ms;
  }
}

// ── Block list ───────────────────────────────────────────────────────────────
// Commands and list rules: BlockList.h. The commands are answered locally and never sent.

// Companion protocol codes used for the local answers (same values as in MyMesh.cpp).
#define FM_RESP_CODE_SENT             6
#define FM_PUSH_CODE_SEND_CONFIRMED   0x82
#define FM_PUSH_CODE_LOGIN_FAIL       0x86

// Adverts of blocked nodes end here: no contact, no "discovered" entry, nothing for the app
// or the UI. Mesh::onRecvPacket() still routes the packet, so relaying in Off-Grid is unchanged.
void MyMesh::onAdvertRecv(mesh::Packet* packet, const mesh::Identity& id, uint32_t timestamp,
                          const uint8_t* app_data, size_t app_data_len) {
  if (_prefs.blocklist.contains(id.pub_key)) return;
  BaseChatMesh::onAdvertRecv(packet, id, timestamp, app_data, app_data_len);
}

// Stand-in packet for messages created on this device (no radio data: direct, no path, SNR 0).
static mesh::Packet* fmLocalPacket() {
  static mesh::Packet pkt;
  pkt.header = ROUTE_TYPE_DIRECT;
  pkt.path_len = 0;
  pkt.payload_len = 0;
  pkt._snr = 0;
  return &pkt;
}

// Adds a node to the list and saves it. Returns false when the list is full.
bool MyMesh::fmBlockAdd(const ContactInfo& contact) {
  if (_prefs.blocklist.add(contact.id.pub_key, contact.name) < 0) return false;
  savePrefs();
  return true;
}

// CMD_SEND_TXT_MSG: a direct message "!block" blocks the recipient instead of being sent.
// The app gets "sent" + "delivered" (so it doesn't retry) and a local reply in the chat.
bool MyMesh::fmBlockDirectMsg(const ContactInfo& recipient, const char* text) {
  if (fmBlockParse(text, NULL) != FM_BLOCK_CMD_BLOCK) return false;

  bool ok = fmBlockAdd(recipient);

  uint32_t ack = 0;
  while (ack == 0) getRNG()->random((uint8_t*)&ack, 4);
  uint32_t timeout = 1000, trip = 0;
  out_frame[0] = FM_RESP_CODE_SENT;
  out_frame[1] = 0;   // direct
  memcpy(&out_frame[2], &ack, 4);
  memcpy(&out_frame[6], &timeout, 4);
  _serial->writeFrame(out_frame, 10);
  out_frame[0] = FM_PUSH_CODE_SEND_CONFIRMED;
  memcpy(&out_frame[1], &ack, 4);
  memcpy(&out_frame[5], &trip, 4);
  _serial->writeFrame(out_frame, 9);

  const char* reply = ok
    ? "[FieldMesh] Blocked. Adverts from this node are ignored now. Delete the contact once - it won't come back."
    : "[FieldMesh] Block list is full (8). Send !blocklist in a channel and free an entry with !unblock <n>.";
  queueMessage(recipient, TXT_TYPE_PLAIN, fmLocalPacket(), getRTCClock()->getCurrentTimeUnique(), NULL, 0, reply);
  return true;
}

// CMD_SEND_LOGIN: the password "!block" blocks a repeater / room server / sensor instead of
// logging in. The app shows a failed login; "!blocklist" in a channel confirms the entry.
bool MyMesh::fmBlockLogin(const ContactInfo& recipient, const char* password) {
  if (fmBlockParse(password, NULL) != FM_BLOCK_CMD_BLOCK) return false;

  fmBlockAdd(recipient);

  uint32_t tag, timeout = 1000;
  memcpy(&tag, recipient.id.pub_key, 4);
  out_frame[0] = FM_RESP_CODE_SENT;
  out_frame[1] = 0;
  memcpy(&out_frame[2], &tag, 4);
  memcpy(&out_frame[6], &timeout, 4);
  _serial->writeFrame(out_frame, 10);
  int i = 0;
  out_frame[i++] = FM_PUSH_CODE_LOGIN_FAIL;
  out_frame[i++] = 0;   // reserved
  memcpy(&out_frame[i], recipient.id.pub_key, 6);
  i += 6;
  _serial->writeFrame(out_frame, i);
  return true;
}

// CMD_SEND_CHANNEL_TXT_MSG: "!blocklist", "!unblock <n>", "!unblock all" (and a stray "!block")
// are answered with a local message in the same channel instead of being sent.
bool MyMesh::fmBlockChannelCmd(uint8_t channel_idx, const char* text, int len) {
  char cmd[32];
  if (text == NULL || len <= 0 || len >= (int)sizeof(cmd)) return false;   // commands are short
  memcpy(cmd, text, len);
  cmd[len] = 0;
  int entry = -1;
  FmBlockCmd c = fmBlockParse(cmd, &entry);
  if (c == FM_BLOCK_CMD_NONE) return false;
  ChannelDetails ch;
  if (!getChannel(channel_idx, ch)) return false;   // normal path reports the bad channel

  char reply[MAX_TEXT_LEN + 1];
  int n = snprintf(reply, sizeof(reply), "FieldMesh: ");
  char* body = reply + n;
  size_t body_size = sizeof(reply) - n;

  switch (c) {
    case FM_BLOCK_CMD_LIST:
      fmBlockListText(_prefs.blocklist, body, body_size);
      break;
    case FM_BLOCK_CMD_UNBLOCK_ALL: {
      int count = _prefs.blocklist.count();
      _prefs.blocklist.clear();
      savePrefs();
      snprintf(body, body_size, "Unblocked all (%d). Nodes return with their next advert.", count);
      break;
    }
    case FM_BLOCK_CMD_UNBLOCK_ONE: {
      char name[FM_BLOCK_NAME_SIZE];
      strcpy(name, _prefs.blocklist.names[entry]);
      if (_prefs.blocklist.remove(entry)) {
        savePrefs();
        snprintf(body, body_size, "Unblocked %d %s. It returns with its next advert.", entry + 1, name);
      } else {
        snprintf(body, body_size, "No entry %d. Send !blocklist.", entry + 1);
      }
      break;
    }
    case FM_BLOCK_CMD_BLOCK:
      snprintf(body, body_size, "To block a node, send !block as a direct message to it (repeater: log in with password !block).");
      break;
    default:   // FM_BLOCK_CMD_INVALID
      snprintf(body, body_size, "Use !unblock <1-%d> or !unblock all.", FM_BLOCK_MAX);
      break;
  }

  writeOKFrame();
  onChannelMessageRecv(ch.channel, fmLocalPacket(), getRTCClock()->getCurrentTimeUnique(), reply);
  return true;
}

// Direct message from the UI: one attempt (the retries like the app are in DmRetry.h, run by the UI).
bool MyMesh::sendDirectMessageAttempt(const uint8_t* pub_key, uint32_t timestamp, uint8_t attempt, const char* text,
                                      bool reset_path, uint32_t& expected_ack, uint32_t& est_timeout, bool& flood) {
  ContactInfo* recipient = lookupContactByPubKey(pub_key, PUB_KEY_SIZE);
  if (recipient == NULL || text == NULL || text[0] == 0) return false;
  if (reset_path) {
    resetPathTo(*recipient);
    dirty_contacts_expiry = futureMillis(5000);   // lazy contacts write, as CMD_RESET_PATH (LAZY_CONTACTS_WRITE_DELAY)
  }
  expected_ack = 0;
  int result = sendMessage(*recipient, timestamp, attempt, text, expected_ack, est_timeout);
  if (result == MSG_SEND_FAILED) return false;
  flood = (result == MSG_SEND_SENT_FLOOD);
  if (expected_ack) {   // same table as messages from the app (ACK handling, no retransmit of our ACK)
    expected_ack_table[next_ack_idx].msg_sent = _ms->getMillis();
    expected_ack_table[next_ack_idx].ack = expected_ack;
    expected_ack_table[next_ack_idx].contact = recipient;
    next_ack_idx = (next_ack_idx + 1) % EXPECTED_ACK_TABLE_SIZE;
  }
  return true;
}
