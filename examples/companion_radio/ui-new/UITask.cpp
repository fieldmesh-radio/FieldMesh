#include "UITask.h"
#include <helpers/TxtDataHelpers.h>
#include "../MyMesh.h"
#include "../OffGrid.h"   // FieldMesh: Off-Grid region label
#include "../FieldMeshVersion.h"   // FieldMesh: version on the splash screen
#include "target.h"

// Copied from simple_repeater (upstream moved these out of MyMesh.h in v1.19)
#ifndef CTL_TYPE_NODE_DISCOVER_REQ
  #define CTL_TYPE_NODE_DISCOVER_REQ      0x80
  #define CTL_TYPE_NODE_DISCOVER_RESP     0x90
#endif
#include <time.h>
#ifdef ENABLE_WIFI_INTERFACE
  #include <WiFi.h>
#endif

#ifndef AUTO_OFF_MILLIS
  #define AUTO_OFF_MILLIS     15000   // 15 seconds
#endif
#ifndef AUTO_SHUTDOWN_LOW_READINGS
  #define AUTO_SHUTDOWN_LOW_READINGS  3   // low readings in a row before auto shutdown
#endif
#define BOOT_SCREEN_MILLIS   3000   // 3 seconds

#ifdef PIN_STATUS_LED
#define LED_ON_MILLIS     20
#define LED_ON_MSG_MILLIS 200
#define LED_CYCLE_MILLIS  4000
#endif

#define LONG_PRESS_MILLIS   1200

// KEY_BACK - physical back button on the L1 (back_btn, single press).
// Value '\x10' does not collide with any known MeshCore KEY_* value.
#define KEY_BACK  '\x10'

// Used both for recent adverts and discovered nodes
#ifndef UI_RECENT_LIST_SIZE
  #define UI_RECENT_LIST_SIZE 4
#endif

#if UI_HAS_JOYSTICK || UI_HAS_ROTARY_INPUT
  #define PRESS_LABEL "press Enter"
#else
  #define PRESS_LABEL "long press"
#endif

#include "icons.h"
#include <helpers/ui/fieldmesh/FmPages.h>   // FieldMesh 2.4 UI building kit
#include "../ChannelText.h"
#include "../QuickReplies.h"   // FieldMesh 2.4: quick replies (one-button boards)
#include "../SideButton.h"     // FieldMesh 2.5: light button presets

#if FM_UI_TESTPATTERN
// FieldMesh 2.4: hardware check of the new UI frame buffer (bit order, offsets, fonts).
// Build flag -D FM_UI_TESTPATTERN=1 shows the test pattern instead of the boot screen;
// any key continues to the normal UI. Pattern and expected image: src/helpers/ui/fieldmesh/FmTestPattern.h
#include <helpers/ui/fieldmesh/FmTestPattern.h>

class FmTestPatternScreen : public UIScreen {
  UITask* _task;
  uint8_t _buf[(200 / 8) * 200];   // largest ui-new display (M1 200x200)

public:
  FmTestPatternScreen(UITask* task) : _task(task) {}

  int render(DisplayDriver& display) override {
    FmCanvas c(_buf, display.width(), display.height());
    fmDrawTestPattern(c);
    display.setColor(UIColor::primary_txt);
    display.drawXbm(0, 0, c.data(), c.width(), c.height());   // whole frame in one call (MSB-first rows)
    return 60000;
  }

  bool handleInput(char c) override {
    _task->gotoHomeScreen();
    return true;
  }
};
#endif

// Formats elapsed time as a relative string: "5s", "3m", "2h"
// Same format on all screens (message history, RECENT, TRACKING).
static void formatRelTime(char* buf, size_t buf_size, uint32_t now, uint32_t then) {
  uint32_t secs = (now >= then) ? (now - then) : 0;
  if (secs < 60)        snprintf(buf, buf_size, "%us", secs);
  else if (secs < 3600) snprintf(buf, buf_size, "%um", secs / 60);
  else                  snprintf(buf, buf_size, "%uh", secs / 3600);
}
// (issue #23) shift a stored RTC timestamp after a clock correction (0 = unset, left as is)
static void shiftTimestamp(uint32_t& ts, int32_t delta_secs) {
  if (ts == 0) return;
  int64_t v = (int64_t)ts + delta_secs;
  ts = (v > 1) ? (uint32_t)v : 1;
}

static float calcDistance(double lat1, double lon1, double lat2, double lon2) {
  if (lat1 == 0.0 && lon1 == 0.0) return -1.0f;  // own position unknown
  if (lat2 == 0.0 && lon2 == 0.0) return -1.0f;  // other position unknown
  const float R = 6371000.0f;  // earth radius in metres
  float dLat = (lat2 - lat1) * (M_PI / 180.0f);
  float dLon = (lon2 - lon1) * (M_PI / 180.0f);
  float a = sinf(dLat/2) * sinf(dLat/2) +
            cosf(lat1 * (M_PI / 180.0f)) * cosf(lat2 * (M_PI / 180.0f)) *
            sinf(dLon/2) * sinf(dLon/2);
  float c = 2 * atan2f(sqrtf(a), sqrtf(1-a));
  return R * c;
}

// ── FieldMesh 2.4 UI ───────────────────────────────────────────────────────
// All screens draw into one 1-bit frame (FmCanvas) with the building kit in
// src/helpers/ui/fieldmesh (layouts from the prototype, PLAN_v2.4.md). loop() adds the toast
// and hands the frame to the driver in one call (DisplayDriver::fmBlit, panel pixels).

#if UI_HAS_JOYSTICK
  #define FM_IN FM_INPUT_JOYSTICK
#else
  #define FM_IN FM_INPUT_ONE_BUTTON
#endif

#ifndef BATT_MIN_MILLIVOLTS
  #define BATT_MIN_MILLIVOLTS 3000
#endif
#ifndef BATT_MAX_MILLIVOLTS
  #define BATT_MAX_MILLIVOLTS 4200
#endif

static uint8_t fm_buf[(200 / 8) * 200];   // one frame of the largest ui-new display (M1 200x200)
static int fm_w = 0, fm_h = 0;
static bool fm_drawn = false;            // a screen drew into fm_buf during this render

// Starts a new frame in panel pixels (falls back to the logical size if the panel is too big)
static FmCanvas fmBegin(DisplayDriver& d) {
  int w = d.fmNativeWidth(), h = d.fmNativeHeight();
  if (FmCanvas::bufferSize(w, h) > (int)sizeof(fm_buf)) { w = d.width(); h = d.height(); }
  if (FmCanvas::bufferSize(w, h) > (int)sizeof(fm_buf)) h = (int)sizeof(fm_buf) / ((w + 7) / 8);
  fm_w = w; fm_h = h; fm_drawn = true;
  FmCanvas c(fm_buf, w, h);
  c.clear();
  return c;
}
static inline FmFonts fmFontsFor(const FmCanvas& c) { return fmFonts(c.height() >= 128); }

static int fmBatteryPercent(uint16_t mv) {
  int pct = ((int)mv - BATT_MIN_MILLIVOLTS) * 100 / (BATT_MAX_MILLIVOLTS - BATT_MIN_MILLIVOLTS);
  return pct < 0 ? 0 : pct > 100 ? 100 : pct;
}

static FmStatus fmStatusOf(UITask* task) {
  FmStatus st;
  memset(&st, 0, sizeof(st));
  st.battPct = fmBatteryPercent(task->getBattMilliVolts());
  st.charging = board.isExternalPowered();
#ifdef PIN_BUZZER
  st.muted = task->isBuzzerQuiet();
#endif
#if ENV_INCLUDE_GPS == 1
  st.gpsOn = the_mesh.getNodePrefs()->gps_enabled;
  st.gpsFix = the_mesh.gpsCycle().hasFreshFix();
#endif
  st.offgrid = the_mesh.isOffGridActive();
  st.locked = task->areButtonsLocked();
  st.blinkOn = (millis() / 500) % 2 == 0;
  return st;
}

static FmArea fmFrame(FmCanvas& c, const FmFonts& f, UITask* task, const char* title, bool sub,
                      const FmPageTab* pages, int nPages, int page, const FmHint* h, int nh) {
  FmFrameSpec s = { title, sub, pages, nPages, page, h, nh, fmStatusOf(task) };
  return fmDrawFrame(c, f, s);
}
static FmArea fmSubFrame(FmCanvas& c, const FmFonts& f, UITask* task, const char* title, const FmHint* h, int nh) {
  return fmFrame(c, f, task, title, true, nullptr, 0, 0, h, nh);
}
#define FM_N(a) ((int)(sizeof(a) / sizeof((a)[0])))

// key hints of the sub screens (by meaning, FmInput.h)
#if UI_HAS_JOYSTICK
static const FmHint FM_H_MENU[]    = { { FM_KEY_OK, "select" } };
static const FmHint FM_H_VIEW[]    = { { FM_KEY_DOWN, "next" }, { FM_KEY_BACK, "back" } };
static const FmHint FM_H_FAVLIST[] = { { FM_KEY_OK, "details" } };
static const FmHint FM_H_FAVINFO[] = { { FM_KEY_OK, "write" }, { FM_KEY_BACK, "back" } };
static const FmHint FM_H_POPUP[]   = { { FM_KEY_OK, "close" } };
static const FmHint FM_H_VIEW_REPLY[]  = { { FM_KEY_OK, "reply" }, { FM_KEY_DOWN, "next" }, { FM_KEY_BACK, "back" } };
static const FmHint FM_H_POPUP_REPLY[] = { { FM_KEY_OK, "reply" }, { FM_KEY_BACK, "close" } };
static const FmHint FM_H_SOS1[]    = { { FM_KEY_HOLD, "continue" }, { FM_KEY_BACK, "cancel" } };
static const FmHint FM_H_SOS2[]    = { { FM_KEY_HOLD, "SEND" }, { FM_KEY_OK, "cancel" } };
static const FmHint FM_H_CHANSEL[] = { { FM_KEY_OK, "write" }, { FM_KEY_BACK, "back" } };
#else
static const FmHint FM_H_MENU[]    = { { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "ok" } };
static const FmHint FM_H_VIEW[]    = { { FM_KEY_PRESS, "next" }, { FM_KEY_2X, "back" } };
static const FmHint FM_H_FAVLIST[] = { { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "details" } };
static const FmHint FM_H_FAVINFO[] = { { FM_KEY_HOLD, "reply" }, { FM_KEY_2X, "back" } };
static const FmHint FM_H_REPLY[]   = { { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "send" } };
static const FmHint FM_H_POPUP[]   = { { FM_KEY_PRESS, "close" } };
static const FmHint FM_H_VIEW_REPLY[]  = { { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "reply" }, { FM_KEY_2X, "back" } };
static const FmHint FM_H_POPUP_REPLY[] = { { FM_KEY_PRESS, "close" }, { FM_KEY_HOLD, "reply" } };
static const FmHint FM_H_SOS1[]    = { { FM_KEY_HOLD, "continue" }, { FM_KEY_PRESS, "cancel" } };
static const FmHint FM_H_SOS2[]    = { { FM_KEY_HOLD, "SEND" }, { FM_KEY_PRESS, "cancel" } };
#endif

static inline uint32_t fmAge(uint32_t now, uint32_t then) { return now >= then ? now - then : 0; }

#if FM_UI_SETTINGS
// FieldMesh 2.5: entries of the settings menu. The Settings page shows them as an overview (no
// cursor, without "Back"), the settings screen lets the user change them.
enum FmSettingsRow {
  FM_SET_SIDE = 0, FM_SET_HOLD, FM_SET_LIGHT,
#ifdef PIN_BUZZER
  FM_SET_KEY_TONE, FM_SET_MSG_TONE,   // 2.5: tones (the SOS alarm always sounds)
#endif
  FM_SET_BACK, FM_SET_COUNT
};
struct FmSettingsValues { char hold[12]; char light[12]; };   // texts the items point to

static void fmSettingsItems(FmMenuItem* items, FmSettingsValues& v, const NodePrefs* p) {
  fmFormatSideHold(v.hold, sizeof(v.hold), fmSideHoldMs(p->side_btn_hold_ms));
  fmFormatLightDelay(v.light, sizeof(v.light), p->ui_backlight_delay);
  items[FM_SET_SIDE]  = { "Button", nullptr, nullptr, FM_MENU_VALUE, 0, false, fmSidePreset(p->side_btn_preset).label };
  items[FM_SET_HOLD]  = { "Long press", nullptr, nullptr, FM_MENU_VALUE, 0, false, v.hold };
  items[FM_SET_LIGHT] = { "Light time", nullptr, nullptr, FM_MENU_VALUE, 0, false, v.light };
#ifdef PIN_BUZZER
  items[FM_SET_KEY_TONE] = { "Key tone", nullptr, nullptr, FM_MENU_TOGGLE, 0, p->key_tone != 0, nullptr };
  items[FM_SET_MSG_TONE] = { "Message tone", nullptr, nullptr, FM_MENU_TOGGLE, 0, p->msg_tone != 0, nullptr };
#endif
  items[FM_SET_BACK]  = { "Back", &fmIcon16_chevron_left, &fmIcon8_chevron_left, FM_MENU_PLAIN, 0, false, nullptr };
}
#endif

// "62.5", "125", "31.25" (no trailing zeros)
static void fmFormatBw(char* out, size_t sz, float bw) {
  snprintf(out, sz, "%.2f", bw);
  char* dot = strchr(out, '.');
  if (dot) {
    char* e = out + strlen(out) - 1;
    while (e > dot && *e == '0') *e-- = 0;
    if (e == dot) *e = 0;
  }
}

// message title: "Direct" for DMs, otherwise the channel name
static void fmChannelTitle(char* out, size_t sz, const char* tag) {
  if (strcmp(tag, "[DM]") == 0) snprintf(out, sz, "%s", FM_T("Direct"));
  else if (strcmp(tag, "[CH]") == 0) snprintf(out, sz, "%s", FM_T("Channel"));
  else fmDisplayName(out, sz, tag);
}

// message body without the "<sender>: " prefix of channel messages
static const char* fmMessageBody(const char* msg, const char* from) {
  size_t n = strlen(from);
  if (n > 0 && strncmp(msg, from, n) == 0 && msg[n] == ':' && msg[n + 1] == ' ') return msg + n + 2;
  return msg;
}

#define FM_KEY_PREFIX 6

// index of the channel with this name, -1 if none (replies to a channel message go to that channel)
static int fmChannelIndexByName(const char* name) {
  if (name == NULL || name[0] == 0 || name[0] == '[') return -1;   // "[DM]" / "[CH]"
  ChannelDetails ch;
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    if (the_mesh.getChannel(i, ch) && ch.name[0] != 0 && strcmp(ch.name, name) == 0) return i;
  }
  return -1;
}

// ── Favourites (Group page, favourites list) ──────────────────────────────
// Read from the contact list on every render: name, last heard (lastmod), position, path.
// Order: with position by distance (needs an own fix), then the rest by last heard.
#define FM_MAX_FAVS 24
struct FmFavStore { char name[33]; char pos[24]; char dm[24]; uint8_t key[PUB_KEY_SIZE]; };
static FmFavStore fm_fav_store[FM_MAX_FAVS];
static FmFavRow fm_favs[FM_MAX_FAVS];
static int fm_num_favs = 0;
static bool fm_favs_fix = false;

static int fmLoadFavs(uint32_t now, const UITask* task = nullptr) {
  GpsCycle& gps = the_mesh.gpsCycle();
  fm_favs_fix = gps.hasFreshFix();
  double own_lat = gps.latitude() / 1000000.0, own_lon = gps.longitude() / 1000000.0;
  static ContactInfo ci;   // static: large struct, keep it off the stack
  static FmFavRow rows[FM_MAX_FAVS];
  static FmFavStore store[FM_MAX_FAVS];
  int n = 0;
  for (uint32_t i = 0; i < MAX_CONTACTS + MAX_ANON_CONTACTS && n < FM_MAX_FAVS; i++) {
    if (!the_mesh.getContactByIdx(i, ci)) break;
    if (ci.name[0] == 0 || !ci.isFav()) continue;
    FmFavStore& s = store[n];
    FmFavRow& r = rows[n];
    fmDisplayName(s.name, sizeof(s.name), ci.name, ci.id.pub_key);
    memcpy(s.key, ci.id.pub_key, PUB_KEY_SIZE);
    r.name = s.name;
    r.age = fmAge(now, ci.lastmod);
    r.hops = ci.out_path_len == OUT_PATH_UNKNOWN ? -1 : (ci.out_path_len & 63);
    r.hasPos = !(ci.gps_lat == 0 && ci.gps_lon == 0);
    r.metres = 0;
    r.pos = nullptr;
    r.dm = task ? task->directMessageState(ci.id.pub_key, s.dm, sizeof(s.dm)) : nullptr;
    if (r.hasPos) {
      snprintf(s.pos, sizeof(s.pos), "%.5f, %.5f", ci.gps_lat / 1000000.0, ci.gps_lon / 1000000.0);
      r.pos = s.pos;
      if (fm_favs_fix) {
        float d = calcDistance(own_lat, own_lon, ci.gps_lat / 1000000.0, ci.gps_lon / 1000000.0);
        r.metres = d < 0 ? 0 : (uint32_t)d;
      }
    }
    n++;
  }
  // sort (insertion, n is small) into fm_favs / fm_fav_store
  int order[FM_MAX_FAVS];
  for (int i = 0; i < n; i++) order[i] = i;
  auto before = [&](int a, int b) {
    bool da = rows[a].hasPos && fm_favs_fix, db = rows[b].hasPos && fm_favs_fix;
    if (da != db) return da;
    if (da) return rows[a].metres < rows[b].metres;
    return rows[a].age < rows[b].age;
  };
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && before(order[j], order[j - 1]); j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
  for (int i = 0; i < n; i++) {
    fm_fav_store[i] = store[order[i]];
    fm_favs[i] = rows[order[i]];
    fm_favs[i].name = fm_fav_store[i].name;
    if (fm_favs[i].pos) fm_favs[i].pos = fm_fav_store[i].pos;
    if (fm_favs[i].dm) fm_favs[i].dm = fm_fav_store[i].dm;
  }
  fm_num_favs = n;
  return n;
}

class SplashScreen : public UIScreen {
  UITask* _task;
  unsigned long dismiss_after;
  char _version_info[12];

public:
  SplashScreen(UITask* task) : _task(task) {
    // strip off dash and commit hash by changing dash to null terminator
    // e.g: v1.2.3-abcdef -> v1.2.3
    const char *ver = FIRMWARE_VERSION;
    const char *dash = strchr(ver, '-');

    int len = dash ? dash - ver : strlen(ver);
    if (len >= sizeof(_version_info)) len = sizeof(_version_info) - 1;
    memcpy(_version_info, ver, len);
    _version_info[len] = 0;

    dismiss_after = millis() + BOOT_SCREEN_MILLIS;
  }

  int render(DisplayDriver& display) override {
    // 2.4: logo, FieldMesh version (set by the release workflow), MeshCore version, build date
    FmCanvas c = fmBegin(display);
    fmDrawSplash(c, fmFontsFor(c), FIELDMESH_VERSION, _version_info, FIRMWARE_BUILD_DATE);
    return 1000;
  }

  void poll() override {
    if (millis() >= dismiss_after) {
      _task->gotoHomeScreen();
    }
  }
};

class HomeScreen : public UIScreen {
  enum HomePage {
    FIRST,
    RECENT,
    TRACKING,   // "Group": all favourites (2.4)
    RADIO,
#if ENV_INCLUDE_GPS == 1
    GPS,
#endif
#if UI_SENSORS_PAGE == 1
    SENSORS,
#endif
#if UI_DISCOVER_SCREEN
    DISCOVERY,  // upstream repeater discovery page
#endif
#if FM_UI_SETTINGS
    SETTINGS,   // 2.5: settings overview, long press opens the settings screen
#endif
    SOS,     // SOS page (after GPS, before count)
    Count    // keep as last
  };

  UITask* _task;
  mesh::RTCClock* _rtc;
  SensorManager* _sensors;
  NodePrefs* _node_prefs;
  uint8_t _page;
  bool _shutdown_init;
  AdvertPath recent[UI_RECENT_LIST_SIZE];
  FmPageTab _tabs[HomePage::Count];
  // OLED: page symbols are shown for a moment after a page change (carousel, animated)
  unsigned long _nav_until = 0, _anim_t0 = 0;
  int8_t _anim_dir = 0;
#if UI_DISCOVER_SCREEN
  DiscoveredNode discovered[DISCOVERED_NODES_TABLE_SIZE]; // not circular, latest discovered nodes are not kept
  uint32_t disc_node_req_tag = 0;
  uint32_t disc_nodes_count = 0;
  uint32_t discovery_req_time = 0;
#endif

  CayenneLPP sensors_lpp;
  int sensors_nb = 0;
  bool sensors_scroll = false;
  int sensors_scroll_offset = 0;
  int next_sensors_refresh = 0;

  void refresh_sensors() {
    if (millis() > next_sensors_refresh) {
      sensors_lpp.reset();
      sensors_nb = 0;
      sensors_lpp.addVoltage(TELEM_CHANNEL_SELF, (float)board.getBattMilliVolts() / 1000.0f);
      sensors.querySensors(0xFF, sensors_lpp);
      LPPReader reader (sensors_lpp.getBuffer(), sensors_lpp.getSize());
      uint8_t channel, type;
      while(reader.readHeader(channel, type)) {
        reader.skipData(type);
        sensors_nb ++;
      }
      sensors_scroll = sensors_nb > UI_RECENT_LIST_SIZE;
      // refresh sensor values every 5 sec, every minute if the display never turns off
      next_sensors_refresh = millis() + (_task->autoOffMs() > 0 ? 5000 : 60000);
    }
  }

  const char* pageTitle(uint8_t p, char* buf, size_t sz) const {
    switch (p) {
      case HomePage::FIRST:    fmDisplayName(buf, sz, _node_prefs->node_name); return buf;
      case HomePage::RECENT:   return "Heard";
      case HomePage::TRACKING: return "Group";
      case HomePage::RADIO:    return "Radio";
#if ENV_INCLUDE_GPS == 1
      case HomePage::GPS:      return "GPS";
#endif
#if UI_SENSORS_PAGE == 1
      case HomePage::SENSORS:  return "Sensors";
#endif
#if UI_DISCOVER_SCREEN
      case HomePage::DISCOVERY: return "Repeaters";
#endif
#if FM_UI_SETTINGS
      case HomePage::SETTINGS: return "Settings";
#endif
      case HomePage::SOS:      return "SOS";
      default:                 return "";
    }
  }

  void changePage(int dir) {
    _page = (_page + HomePage::Count + dir) % HomePage::Count;
    _nav_until = millis() + 1000;
    _anim_t0 = millis();
    _anim_dir = (int8_t)dir;
  }

  int onlineTotal(uint32_t now_ts) {
    // Online counter: advert senders + message-only senders (no double-counting), 30 min window.
    // Full advert_paths[] ring buffer, so the counter is not capped at UI_RECENT_LIST_SIZE.
    static AdvertPath adv_buf[ADVERT_PATH_TABLE_SIZE];   // static: large, keep it off the stack
    int adv_count = the_mesh.getRecentlyHeard(adv_buf, ADVERT_PATH_TABLE_SIZE);
    int adv_fresh = 0;
    for (int i = 0; i < adv_count; i++) {
      if (adv_buf[i].name[0] == 0) continue;
      if (fmAge(now_ts, adv_buf[i].recv_timestamp) <= FM_ONLINE_SECS) adv_fresh++;
    }
    return _task->countOnlineNodesExcluding(now_ts, FM_ONLINE_SECS, adv_buf, adv_count) + adv_fresh;
  }

public:
  HomeScreen(UITask* task, mesh::RTCClock* rtc, SensorManager* sensors, NodePrefs* node_prefs)
     : _task(task), _rtc(rtc), _sensors(sensors), _node_prefs(node_prefs), _page(0),
       _shutdown_init(false), sensors_lpp(200) {
    _tabs[HomePage::FIRST]    = { &fmIcon16_home };
    _tabs[HomePage::RECENT]   = { &fmIcon16_people };
    _tabs[HomePage::TRACKING] = { &fmIcon16_fm_marker };
    _tabs[HomePage::RADIO]    = { &fmIcon16_signal };
#if ENV_INCLUDE_GPS == 1
    _tabs[HomePage::GPS]      = { &fmIcon16_target };
#endif
#if UI_SENSORS_PAGE == 1
    _tabs[HomePage::SENSORS]  = { &fmIcon16_magnifying_glass };
#endif
#if UI_DISCOVER_SCREEN
    _tabs[HomePage::DISCOVERY] = { &fmIcon16_rss };
#endif
#if FM_UI_SETTINGS
    _tabs[HomePage::SETTINGS] = { &fmIcon16_fm_cog };
#endif
    _tabs[HomePage::SOS]      = { nullptr };   // warning triangle
  }

#if UI_DISCOVER_SCREEN
  bool sendDiscoverRequest() {
    uint8_t cmd_bytes[6];
    cmd_bytes[0] = CTL_TYPE_NODE_DISCOVER_REQ | 1; // DISCOVER_REQ | prefix only
    cmd_bytes[1] = 0xFF;     // Repeaters
    the_mesh.getRNG()->random((uint8_t *) &disc_node_req_tag, 4);  // generate random tag
    memcpy(&cmd_bytes[2], &disc_node_req_tag, 4);
    disc_nodes_count = 0;
    mesh::Packet* req = the_mesh.createControlData(cmd_bytes, sizeof(cmd_bytes));
    if (req) {
      the_mesh.sendZeroHop(req);
      discovery_req_time = millis();
      return true;
    }
    return false;
  }

  void handleDiscoverResponse(const mesh::Packet* packet) {
    if (disc_nodes_count < DISCOVERED_NODES_TABLE_SIZE && memcmp(&packet->payload[2], &disc_node_req_tag, 4) == 0) {
      auto d = &discovered[disc_nodes_count++];
      memcpy(d->pubkey_prefix, &packet->payload[6], 8);
      d->type = packet->payload[0] & 0xF;
      d->snr_out = ((int8_t)packet->payload[1]) / 4.0;
      d->snr_in = radio_driver.getLastSNR();
      ContactInfo* c = the_mesh.lookupContactByPubKey(&packet->payload[6], 8);
      if (c != NULL) {
        strncpy(d->name, c->name, 32);
      } else {
        d->name[0] = 0;
      }
    }
  }
#endif

  void poll() override {
    if (_shutdown_init && !_task->isButtonPressed()) {  // must wait for USR button to be released
      _task->shutdown();
    }
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    uint32_t now_ts = _rtc->getCurrentTime();
    char title[33];
    int delay_ms = 5000;

    // key hint of the page: OK = harmless action, HOLD = action with an effect on others
    FmHint h[1];
    int nh = 0;
    auto act = [&](const char* t, bool safe) { h[0].key = fmActionKey(FM_IN, safe); h[0].text = t; nh = 1; };
    switch (_page) {
      case HomePage::FIRST:    act("messages", true); break;
      case HomePage::RECENT:   act("send advert", false); break;
      case HomePage::TRACKING: act("menu", false); break;
      case HomePage::RADIO:    act(the_mesh.isOffGridActive() ? "Off-Grid off" : "Off-Grid on", false); break;
#if ENV_INCLUDE_GPS == 1
      case HomePage::GPS:      act(_node_prefs->gps_enabled ? "GPS off" : "GPS on", true); break;
#endif
#if UI_DISCOVER_SCREEN
      case HomePage::DISCOVERY: act("search", true); break;
#endif
#if FM_UI_SETTINGS
      case HomePage::SETTINGS: act("change", true); break;
#endif
      case HomePage::SOS:      act("SOS", false); break;
      default: break;
    }
    FmArea a = fmFrame(c, f, _task, pageTitle(_page, title, sizeof(title)), false, _tabs, HomePage::Count, _page, h, nh);

    if (_page == HomePage::FIRST) {
      FmStartView v;
      v.appConn = _task->hasConnection();
      v.unread = _task->getNumUnread();
      v.online = onlineTotal(now_ts);
      static char fav[33];
      const char* fav_name = _task->getLatestFavoriteName();
      v.favName = nullptr;
      if (fav_name != nullptr && fav_name[0] != 0) {
        fmDisplayName(fav, sizeof(fav), fav_name);
        v.favName = fav;
      }
      v.favAge = fmAge(now_ts, _task->getLatestFavoriteTime());
      v.gpsShare = the_mesh.isAutoAdvertEnabled();
      v.offgrid = the_mesh.isOffGridActive();
      fmDrawStart(c, f, a, v);
    } else if (_page == HomePage::RECENT) {
      the_mesh.getRecentlyHeard(recent, UI_RECENT_LIST_SIZE);
      static char names[UI_RECENT_LIST_SIZE][33];
      FmHeardRow rows[UI_RECENT_LIST_SIZE];
      int n = 0;
      for (int i = 0; i < UI_RECENT_LIST_SIZE; i++) {
        if (recent[i].name[0] == 0) continue;  // empty slot
        fmDisplayName(names[n], sizeof(names[n]), recent[i].name, recent[i].pubkey_prefix);
        rows[n].name = names[n];
        rows[n].age = fmAge(now_ts, recent[i].recv_timestamp);
        n++;
      }
      fmDrawHeard(c, f, a, rows, n);
    } else if (_page == HomePage::TRACKING) {
      int n = fmLoadFavs(now_ts);
      fmDrawGroup(c, f, a, fm_favs, n, fm_favs_fix);
    } else if (_page == HomePage::RADIO) {
      char fq[16], bw[12];
      snprintf(fq, sizeof(fq), "%.3f", _node_prefs->freq);
      fmFormatBw(bw, sizeof(bw), _node_prefs->bw);
      FmRadioView r = { fq, bw, _node_prefs->sf, _node_prefs->cr, _node_prefs->tx_power_dbm,
                        radio_driver.getNoiseFloor(), the_mesh.isOffGridActive(),
                        (uint32_t)the_mesh.getNumSentFlood(), (uint32_t)the_mesh.getRelaySkipped() };
      fmDrawRadio(c, f, a, r);
#if ENV_INCLUDE_GPS == 1
    } else if (_page == HomePage::GPS) {
      LocationProvider* nmea = sensors.getLocationProvider();
      char lat[16] = "", lon[16] = "", alt[16] = "";
      FmGpsView g = { (bool)_node_prefs->gps_enabled, false, 0, lat, lon, alt };
  #ifdef PIN_GPS_SWITCH
      if (g.on && !GpsCycle::hardwareSwitchOn()) {
        fmDrawEmpty(c, f, a, fmIcon16_target, fmIcon8_target, "GPS switch is off");
      } else
  #endif
      if (nmea == NULL) {
        fmDrawEmpty(c, f, a, fmIcon16_target, fmIcon8_target, "No GPS");
      } else {
        g.fix = nmea->isActive() && nmea->isValid();
        if (g.fix) {
          g.sats = nmea->satellitesCount();
          snprintf(lat, sizeof(lat), "%.5f", nmea->getLatitude() / 1000000.0);
          snprintf(lon, sizeof(lon), "%.5f", nmea->getLongitude() / 1000000.0);
          snprintf(alt, sizeof(alt), "%ld m", (long)(nmea->getAltitude() / 1000));
        }
        fmDrawGps(c, f, a, g);
      }
      delay_ms = 2000;
#endif
#if UI_SENSORS_PAGE == 1
    } else if (_page == HomePage::SENSORS) {
      refresh_sensors();
      char buf[30];
      char name[30];
      LPPReader r(sensors_lpp.getBuffer(), sensors_lpp.getSize());
      for (int i = 0; i < sensors_scroll_offset; i++) {
        uint8_t channel, type;
        r.readHeader(channel, type);
        r.skipData(type);
      }
      int y = a.y;
      for (int i = 0; i < (sensors_scroll ? UI_RECENT_LIST_SIZE : sensors_nb); i++) {
        uint8_t channel, type;
        if (!r.readHeader(channel, type)) { // reached end, reset
          r.reset();
          r.readHeader(channel, type);
        }
        float v;
        switch (type) {
          case LPP_GPS: { float lat, lon, alt; r.readGPS(lat, lon, alt); strcpy(name, "gps"); snprintf(buf, sizeof(buf), "%.4f %.4f", lat, lon); break; }
          case LPP_VOLTAGE: r.readVoltage(v); strcpy(name, "voltage"); snprintf(buf, sizeof(buf), "%.2f", v); break;
          case LPP_CURRENT: r.readCurrent(v); strcpy(name, "current"); snprintf(buf, sizeof(buf), "%.3f", v); break;
          case LPP_TEMPERATURE: r.readTemperature(v); strcpy(name, "temperature"); snprintf(buf, sizeof(buf), "%.2f", v); break;
          case LPP_RELATIVE_HUMIDITY: r.readRelativeHumidity(v); strcpy(name, "humidity"); snprintf(buf, sizeof(buf), "%.2f", v); break;
          case LPP_BAROMETRIC_PRESSURE: r.readPressure(v); strcpy(name, "pressure"); snprintf(buf, sizeof(buf), "%.2f", v); break;
          case LPP_ALTITUDE: r.readAltitude(v); strcpy(name, "altitude"); snprintf(buf, sizeof(buf), "%.0f", v); break;
          case LPP_POWER: r.readPower(v); strcpy(name, "power"); snprintf(buf, sizeof(buf), "%.2f", v); break;
          default: r.skipData(type); strcpy(name, "unk"); buf[0] = 0;
        }
        if (y + f.body->lineHeight() - 2 > a.b) break;
        c.text(*f.body, a.x, y, name);
        fm::textR(c, *f.body, a.x + a.w, y, buf);
        y += f.pitch + 1;
      }
      if (sensors_scroll) sensors_scroll_offset = (sensors_scroll_offset+1)%sensors_nb;
      else sensors_scroll_offset = 0;
#endif
#if UI_DISCOVER_SCREEN
    } else if (_page == HomePage::DISCOVERY) {
      static char names[DISCOVERED_NODES_TABLE_SIZE][33];
      FmRepeaterRow rows[DISCOVERED_NODES_TABLE_SIZE];
      int n = (int)disc_nodes_count;
      for (int i = 0; i < n; i++) {
        auto d = &discovered[i];
        if (d->name[0] != 0 && _node_prefs->ui_nd_name) fmDisplayName(names[i], sizeof(names[i]), d->name, d->pubkey_prefix);
        else mesh::Utils::toHex(names[i], d->pubkey_prefix, 4);
        rows[i].name = names[i];
        rows[i].snrOut = d->snr_out;
        rows[i].snrIn = d->snr_in;
      }
      bool searching = discovery_req_time != 0 && millis() < discovery_req_time + 5000;
      if (n == 0 && searching) fmDrawEmpty(c, f, a, fmIcon16_rss, fmIcon8_rss, "Searching...");
      else fmDrawRepeaters(c, f, a, rows, n, discovery_req_time != 0);
      if (searching) delay_ms = 1000;   // more frequent updates just after the request
#endif
#if FM_UI_SETTINGS
    } else if (_page == HomePage::SETTINGS) {
      FmMenuItem items[FM_SET_COUNT];
      FmSettingsValues v;
      fmSettingsItems(items, v, _node_prefs);
      // overview: no cursor, no "Back". The entries have no icons, so the text moves into the icon
      // column: "Button" and "Light/Lock" do not fit next to each other otherwise.
      a.x -= 20;
      a.w += 20;
      fmDrawMenu(c, f, a, items, FM_SET_BACK, -1);
#endif
    } else if (_page == HomePage::SOS) {
      fmDrawSosPage(c, f, a);
    }

    if (!f.large) {
      unsigned long ms = millis();
      if (ms < _nav_until) {   // carousel after a page change
        float shift = 0;
        unsigned long dt = ms - _anim_t0;
        if (dt < 220) {
          float t = dt / 220.0f, e = 1 - (1 - t) * (1 - t) * (1 - t);   // ease-out
          shift = (1 - e) * _anim_dir;
          delay_ms = 30;
        } else if ((int)(_nav_until - ms) < delay_ms) {
          delay_ms = (int)(_nav_until - ms) + 1;
        }
        fmDrawCarousel(c, _tabs, HomePage::Count, _page, shift);
      }
      FmStatus st = fmStatusOf(_task);
      if (st.gpsOn && !st.gpsFix && delay_ms > 500) delay_ms = 500;   // searching GPS ring blinks
    }
    return delay_ms;
  }

  bool handleInput(char c) override {
    if (c == KEY_LEFT || c == KEY_PREV) {
      changePage(-1);
      return true;
    }
    if (c == KEY_NEXT || c == KEY_RIGHT) {
      changePage(1);
      return true;
    }
#if UI_HAS_JOYSTICK
    // L1 — short joystick press on FIRST page opens MsgFilterScreen
    if (c == KEY_ENTER && _page == HomePage::FIRST) {
      _task->gotoMsgFilter();
      return true;
    }
#endif
#if ENV_INCLUDE_GPS == 1
    if (c == KEY_ENTER && _page == HomePage::GPS) {
      _task->toggleGPS();
      return true;
    }
#endif
#if UI_SENSORS_PAGE == 1
    if (c == KEY_ENTER && _page == HomePage::SENSORS) {
      _task->toggleGPS();
      next_sensors_refresh=0;
      return true;
    }
#endif
#if UI_DISCOVER_SCREEN
    if (c == KEY_ENTER && _page == HomePage::DISCOVERY) {
      if (millis() > discovery_req_time + 5000) { // rate limiter
        sendDiscoverRequest();
      }
      return true;
    }
    if (c == KEY_SELECT && _page == HomePage::DISCOVERY) {
      _node_prefs->ui_nd_name = !_node_prefs->ui_nd_name;   // same setting as "set ui.nd_name"
      the_mesh.savePrefs();
      return true;
    }
#endif
    return false;
  }

#if UI_DISCOVER_SCREEN
  bool isOnDiscoveryPage() const { return _page == HomePage::DISCOVERY; }
#else
  bool isOnDiscoveryPage() const { return false; }
#endif
  bool isOnRecentPage()   const { return _page == HomePage::RECENT; }
  bool isOnTrackingPage() const { return _page == HomePage::TRACKING; }
  bool isOnRadioPage()    const { return _page == HomePage::RADIO; }
#if ENV_INCLUDE_GPS == 1
  bool isOnGpsPage()      const { return _page == HomePage::GPS; }
#else
  bool isOnGpsPage()      const { return false; }
#endif
  bool isOnSOSPage()      const { return _page == HomePage::SOS; }
#if FM_UI_SETTINGS
  bool isOnSettingsPage() const { return _page == HomePage::SETTINGS; }
#endif
  bool isOnFirstPage()    const { return _page == HomePage::FIRST; }
};

// ── Message History Screen ─────────────────────────────────────────────────
// Shows one message per view, scrollable.
// Owns the MsgEntry ring buffer for all devices.
class MsgHistoryScreen : public UIScreen {
  UITask*          _task;
  mesh::RTCClock*  _rtc;

  struct MsgEntry {
    uint32_t timestamp;
    char from_name[33];
    char channel_tag[16];
    char msg[80];
    bool is_favorite;
    bool valid;           // true = entry in use, false = deleted/empty
    bool has_key;         // 2.4: direct message from a known contact -> reply as direct message
    uint8_t key[FM_KEY_PREFIX];
    int8_t ch_idx;        // 2.4: channel message -> reply to this channel (-1: none)
  };
  #define MAX_HISTORY_MSGS 32
  int num_total;            // number of valid entries in RAM = message counter on HomeScreen
  int head;                 // index added last
  int display_idx;          // message currently shown
  bool _show_favorites_only;
  int _scroll = 0, _max_scroll = 0;   // lines of a long message (2.4)
  MsgEntry history[MAX_HISTORY_MSGS];

  // Search backwards from start_idx for the first valid (and visible) entry
  int firstValidFrom(int start_idx) const {
    for (int i = 0; i < MAX_HISTORY_MSGS; i++) {
      int idx = (start_idx + MAX_HISTORY_MSGS - i) % MAX_HISTORY_MSGS;
      if (history[idx].valid) {
        if (!_show_favorites_only || history[idx].is_favorite) return idx;
      }
    }
    return -1; // no valid entry found
  }

  // Find next older valid and visible entry from current_idx
  int nextValidFrom(int current_idx) const {
    for (int i = 1; i < MAX_HISTORY_MSGS; i++) {
      int idx = (current_idx + MAX_HISTORY_MSGS - i) % MAX_HISTORY_MSGS;
      if (history[idx].valid) {
        if (!_show_favorites_only || history[idx].is_favorite) return idx;
      }
    }
    return -1;
  }

  bool hasAnyFavorite() const {
    for (int i = 0; i < MAX_HISTORY_MSGS; i++) {
      if (history[i].valid && history[i].is_favorite) return true;
    }
    return false;
  }

  // Delete entry from RAM and update HomeScreen counter
  void deleteEntry(int idx) {
    if (!history[idx].valid) return;
    bool was_favorite = history[idx].is_favorite;
    memset(&history[idx], 0, sizeof(MsgEntry)); // valid = false through memset
    if (num_total > 0) num_total--;
    _task->setUnreadCount(num_total);
    if (was_favorite && !hasAnyFavorite()) {
      _task->clearFavoriteCache();
    }
  }

public:
  MsgHistoryScreen(UITask* task, mesh::RTCClock* rtc)
    : _task(task), _rtc(rtc), num_total(0),
      head(MAX_HISTORY_MSGS - 1), display_idx(0), _show_favorites_only(false) {
    memset(history, 0, sizeof(history));
  }

  // Called by MsgFilterScreen before setCurrScreen()
  void setFilter(bool favorites_only) {
    _show_favorites_only = favorites_only;
    _scroll = 0;
    int v = firstValidFrom(head);
    display_idx = (v >= 0) ? v : head;
  }

  // Add new message — only when app is NOT connected (called by UITask::newMsg)
  void addMessage(uint8_t path_len, const char* from_name, const char* msg_text, bool is_favorite = false, const char* channel_name = nullptr,
                  const uint8_t* sender_key = nullptr, int ch_idx = -1) {
    head = (head + 1) % MAX_HISTORY_MSGS;

    // If the new head slot was still occupied (ring buffer full): correct the counter
    if (history[head].valid) {
      if (num_total > 0) num_total--;
    }

    auto p = &history[head];
    memset(p, 0, sizeof(MsgEntry));
    p->valid       = true;
    p->timestamp   = _rtc->getCurrentTime();
    p->is_favorite = is_favorite;

    strncpy(p->from_name, from_name ? from_name : "", sizeof(p->from_name) - 1);

    // channel name (or "[DM]" from onMessageRecv) first, path_len only as fallback
    if (channel_name && channel_name[0]) {
      strncpy(p->channel_tag, channel_name, sizeof(p->channel_tag) - 1);
      p->channel_tag[sizeof(p->channel_tag) - 1] = 0;
    } else if (path_len == 0xFF) {
      strcpy(p->channel_tag, "[DM]");
    } else {
      strcpy(p->channel_tag, "[CH]");
    }

    strncpy(p->msg, msg_text ? msg_text : "", sizeof(p->msg) - 1);
    if (sender_key) { memcpy(p->key, sender_key, FM_KEY_PREFIX); p->has_key = true; }
    p->ch_idx = (int8_t)ch_idx;

    num_total++;
    display_idx = head;
    _scroll = 0;
    _task->setUnreadCount(num_total); // update the HomeScreen counter
  }

  // Delete all entries — on app connect sync and on long press
  void clearAll() {
    memset(history, 0, sizeof(history));
    num_total  = 0;
    head       = MAX_HISTORY_MSGS - 1;
    display_idx = 0;
    _task->setUnreadCount(0);
    _task->clearFavoriteCache();
  }

  int getNumTotal() const { return num_total; }

  // (issue #23) clock correction — keep relative times plausible
  void shiftTimestamps(int32_t delta_secs) {
    for (int i = 0; i < MAX_HISTORY_MSGS; i++) {
      if (history[i].valid) shiftTimestamp(history[i].timestamp, delta_secs);
    }
  }

  // 2.4: favourites' messages can be answered: channel messages in their channel, direct messages
  // as a direct message to the sender
  static bool canReply(const MsgEntry& e) { return e.is_favorite && (e.ch_idx >= 0 || e.has_key); }

  int getNumFavorites() const {
    int n = 0;
    for (int i = 0; i < MAX_HISTORY_MSGS; i++) if (history[i].valid && history[i].is_favorite) n++;
    return n;
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);

    // Ensure display_idx is valid and visible
    if (!history[display_idx].valid ||
        (_show_favorites_only && !history[display_idx].is_favorite)) {
      int v = firstValidFrom(head);
      display_idx = (v >= 0) ? v : head;
    }

    // visible entries and the position of the shown one (newest first)
    int visible = 0, pos = 0;
    for (int i = 0; i < MAX_HISTORY_MSGS; i++) {
      int idx = (head + MAX_HISTORY_MSGS - i) % MAX_HISTORY_MSGS;
      if (history[idx].valid && (!_show_favorites_only || history[idx].is_favorite)) {
        if (idx == display_idx) pos = visible;
        visible++;
      }
    }

    if (visible == 0) {
      FmArea a = fmSubFrame(c, f, _task, "Messages", FM_H_VIEW, FM_N(FM_H_VIEW));
      fmDrawEmpty(c, f, a, fmIcon16_envelope_closed, fmIcon8_envelope_closed,
                  _show_favorites_only ? "No favourites" : "No messages");
      return 5000;
    }

    auto p = &history[display_idx];
    char title[33], from[33];
    fmChannelTitle(title, sizeof(title), p->channel_tag);
    fmDisplayName(from, sizeof(from), p->from_name);
    bool reply = canReply(*p);
    FmArea a = reply ? fmSubFrame(c, f, _task, title, FM_H_VIEW_REPLY, FM_N(FM_H_VIEW_REPLY))
                     : fmSubFrame(c, f, _task, title, FM_H_VIEW, FM_N(FM_H_VIEW));
    FmMsgView m = { from, p->is_favorite, fmAge(_rtc->getCurrentTime(), p->timestamp), pos, visible,
                    fmMessageBody(p->msg, p->from_name) };
    _max_scroll = fmDrawMessage(c, f, a, m, _scroll);
    if (_scroll > _max_scroll) _scroll = _max_scroll;

    return _task->autoOffMs() == 0 ? 10000 : 5000;
  }

  bool handleInput(char c) override {
#if UI_HAS_JOYSTICK
    if (c == KEY_PREV) {   // up: scroll back
      if (_scroll > 0) _scroll--;
      return true;
    }
    if (c == KEY_NEXT || c == KEY_RIGHT) {
#else
    if (c == KEY_NEXT || c == KEY_RIGHT) {
#endif
      // long message: scroll first
      if (_scroll < _max_scroll) {
        _scroll++;
        return true;
      }
      // Delete current message, navigate to next
      _scroll = 0;
      _max_scroll = 0;
      int next = nextValidFrom(display_idx);
      deleteEntry(display_idx);
      if (next >= 0 && history[next].valid) {
        display_idx = next;
      } else {
        // No further message — return to HomeScreen
        _task->gotoHomeScreen();
      }
      return true;
    }

    // 2.4: reply to a favourite (one button: hold, joystick: OK). "Delete all" is in the Messages menu now.
    if (c == KEY_ENTER) {
      auto p = &history[display_idx];
      if (p->valid && canReply(*p)) {
        _scroll = 0;
        if (p->ch_idx >= 0) _task->replyToChannel((uint8_t)p->ch_idx, this);
        else _task->replyTo(p->key, p->from_name, this);
      }
      return true;
    }

#if UI_HAS_JOYSTICK
    // L1: back key → return to MsgFilterScreen (without deleting)
    if (c == KEY_BACK || c == KEY_LEFT) {
      _scroll = 0;
      _task->gotoMsgFilter();
      return true;
    }
#else
    // M1: double-click (KEY_PREV) = return to MsgFilterScreen (without deleting)
    if (c == KEY_PREV) {
      _scroll = 0;
      _task->gotoMsgFilter();
      return true;
    }
#endif
    return false;
  }
};


// ── Message Filter Screen ──────────────────────────────────────────────────
// Messages menu: all / favourites (with counts), on joystick boards also "Send message", back.
class MsgFilterScreen : public UIScreen {
  UITask* _task;
  UIScreen* _history;

#if UI_HAS_JOYSTICK
  enum Row { ROW_ALL = 0, ROW_FAVORITES, ROW_SEND, ROW_DELETE, ROW_BACK, ROW_COUNT } _cursor;
#else
  enum Row { ROW_ALL = 0, ROW_FAVORITES, ROW_REPLIES, ROW_DELETE, ROW_BACK, ROW_COUNT } _cursor;
#endif
  NodePrefs* _prefs;

public:
  MsgFilterScreen(UITask* task, UIScreen* history, NodePrefs* prefs)
    : _task(task), _history(history), _cursor(ROW_ALL), _prefs(prefs) {}

  // 2.4: was a long press in the message view (that is "reply" now)
  void deleteAll() {
    MsgHistoryScreen* h = (MsgHistoryScreen*)_history;
    if (h->getNumTotal() == 0) { _task->showAlert("No messages", 1000); return; }
    h->clearAll();
    _task->notify(UIEventType::ack);
    _task->showAlert("All deleted", 1500);
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    MsgHistoryScreen* h = (MsgHistoryScreen*)_history;
    FmMenuItem items[ROW_COUNT] = {
      { "All messages", &fmIcon16_envelope_closed, &fmIcon8_envelope_closed, FM_MENU_COUNT, h->getNumTotal(), false },
      { "Favourites", &fmIcon16_star, &fmIcon8_star, FM_MENU_COUNT, h->getNumFavorites(), false },
#if UI_HAS_JOYSTICK
      { "Send message", &fmIcon16_comment_square, &fmIcon8_comment_square, FM_MENU_PLAIN, 0, false, nullptr },
#else
      { "Quick replies", &fmIcon16_comment_square, &fmIcon8_comment_square, FM_MENU_VALUE, 0, false,
        FM_QUICK_REPLY_LANG_NAMES[_prefs->quick_reply_lang < FM_QUICK_REPLY_LANGS ? _prefs->quick_reply_lang : 0] },
#endif
      { "Delete all", &fmIcon16_trash, &fmIcon8_trash, FM_MENU_PLAIN, 0, false, nullptr },
      { "Back", &fmIcon16_chevron_left, &fmIcon8_chevron_left, FM_MENU_PLAIN, 0, false },
    };
    FmArea a = fmSubFrame(c, f, _task, "Messages", FM_H_MENU, FM_N(FM_H_MENU));
    fmDrawMenu(c, f, a, items, ROW_COUNT, _cursor);
    return 5000;
  }

  bool handleInput(char c) override {
#if UI_HAS_JOYSTICK
    if (c == KEY_PREV) {
      _cursor = (Row)(((int)_cursor + ROW_COUNT - 1) % ROW_COUNT);
      return true;
    }
    if (c == KEY_NEXT) {
      _cursor = (Row)(((int)_cursor + 1) % ROW_COUNT);
      return true;
    }
    if (c == KEY_ENTER || c == KEY_RIGHT) {
      switch (_cursor) {
        case ROW_ALL:
        case ROW_FAVORITES:
          ((MsgHistoryScreen*)_history)->setFilter(_cursor == ROW_FAVORITES);
          _task->setCurrScreen(_history);
          break;
        case ROW_SEND:
          _task->gotoChannelSelect();
          break;
        case ROW_DELETE:
          deleteAll();
          break;
        default:
          _task->gotoHomeScreen();
          break;
      }
      return true;
    }
    // Back button, left or KEY_SELECT → return to HomeScreen
    if (c == KEY_SELECT || c == KEY_BACK || c == KEY_LEFT) {
      _task->gotoHomeScreen();
      return true;
    }
#else
    // one button: press = next entry, hold = select (via handleLongPress → KEY_ENTER), 2x = back
    if (c == KEY_NEXT || c == KEY_RIGHT) {
      _cursor = (Row)(((int)_cursor + 1) % ROW_COUNT);
      return true;
    }
    if (c == KEY_PREV || c == KEY_LEFT) {
      _task->gotoHomeScreen();
      return true;
    }
    if (c == KEY_ENTER) {
      if (_cursor == ROW_BACK) {
        _task->gotoHomeScreen();
      } else if (_cursor == ROW_DELETE) {
        deleteAll();
      } else if (_cursor == ROW_REPLIES) {   // switch the language of the quick replies
        _prefs->quick_reply_lang = (_prefs->quick_reply_lang + 1) % FM_QUICK_REPLY_LANGS;
        the_mesh.savePrefs();
        _task->notify(UIEventType::ack);
      } else {
        ((MsgHistoryScreen*)_history)->setFilter(_cursor == ROW_FAVORITES);
        _task->setCurrScreen(_history);
      }
      return true;
    }
#endif
    return false;
  }
};

// ── Favourite Popup Screen ─────────────────────────────────────────────────
// Opens automatically when a message from a favourite arrives.
// Always shows only the LAST favourite message (one slot, no buffer).
// Dismissing deletes nothing - the message stays in MsgHistoryScreen.
// M1: short press = dismiss (long press does nothing)
// L1: back button = dismiss, short joystick press = dismiss (long press does nothing)
class FavPreviewScreen : public UIScreen {
  UITask*         _task;
  mesh::RTCClock* _rtc;

  struct {
    uint32_t timestamp;
    char     from_name[33];
    char     channel_tag[16];
    char     msg[80];
    bool     has_key;
    uint8_t  key[FM_KEY_PREFIX];
    int      ch_idx;
  } _entry;
  bool _has_entry = false;

public:
  FavPreviewScreen(UITask* task, mesh::RTCClock* rtc) : _task(task), _rtc(rtc) {}

  // (issue #23) clock correction — keep relative time plausible
  void shiftTimestamps(int32_t delta_secs) {
    if (_has_entry) shiftTimestamp(_entry.timestamp, delta_secs);
  }

  // Called by UITask::newMsg() — always overwrites the last entry.
  void setMessage(uint8_t path_len, const char* from_name, const char* text, const char* channel_name = nullptr,
                  const uint8_t* sender_key = nullptr, int ch_idx = -1) {
    _entry.timestamp = _rtc->getCurrentTime();
    _entry.ch_idx = ch_idx;
    _entry.has_key = sender_key != nullptr;
    if (sender_key) memcpy(_entry.key, sender_key, FM_KEY_PREFIX);
    strncpy(_entry.from_name, from_name, sizeof(_entry.from_name) - 1);
    _entry.from_name[sizeof(_entry.from_name) - 1] = 0;
    // channel name (or "[DM]" from onMessageRecv) first, path_len only as fallback
    if (channel_name && channel_name[0]) {
      strncpy(_entry.channel_tag, channel_name, sizeof(_entry.channel_tag) - 1);
      _entry.channel_tag[sizeof(_entry.channel_tag) - 1] = 0;
    } else if (path_len == 0xFF) {
      strncpy(_entry.channel_tag, "[DM]", sizeof(_entry.channel_tag));
    } else {
      strncpy(_entry.channel_tag, "[CH]", sizeof(_entry.channel_tag));
    }
    strncpy(_entry.msg, text, sizeof(_entry.msg) - 1);
    _entry.msg[sizeof(_entry.msg) - 1] = 0;
    _has_entry = true;
  }

  int render(DisplayDriver& display) override {
    if (!_has_entry) {
      // should never happen - just in case
      _task->gotoHomeScreen();
      return 100;
    }
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    char title[33], from[33];
    fmChannelTitle(title, sizeof(title), _entry.channel_tag);
    fmDisplayName(from, sizeof(from), _entry.from_name);
    bool reply = _entry.ch_idx >= 0 || _entry.has_key;
    FmArea a = reply ? fmSubFrame(c, f, _task, title, FM_H_POPUP_REPLY, FM_N(FM_H_POPUP_REPLY))
                              : fmSubFrame(c, f, _task, title, FM_H_POPUP, FM_N(FM_H_POPUP));
    FmMsgView m = { from, true, fmAge(_rtc->getCurrentTime(), _entry.timestamp), 0, 0,
                    fmMessageBody(_entry.msg, _entry.from_name) };
    fmDrawMessage(c, f, a, m, 0);
    return _task->autoOffMs() == 0 ? 10000 : 5000;
  }

  bool handleInput(char c) override {
    // one button: press = close, hold = reply (via handleLongPress -> KEY_ENTER)
    // joystick: OK = reply (close if the sender is unknown), Back = close
    if (c == KEY_ENTER && _has_entry && (_entry.ch_idx >= 0 || _entry.has_key)) {   // afterwards back to the home screen
      if (_entry.ch_idx >= 0) _task->replyToChannel((uint8_t)_entry.ch_idx, nullptr);
      else _task->replyTo(_entry.key, _entry.from_name, nullptr);
      return true;
    }
    if (c == KEY_NEXT || c == KEY_BACK || c == KEY_ENTER) {
      _task->gotoHomeScreen();
      return true;
    }
    return false;
  }
};

// ── Message Compose Screen (L1 only) ───────────────────────────────────────
// Keyboard screen for typing a message. 4-row QWERTY grid.
// Must be defined BEFORE ChannelSelectScreen (cast in ChannelSelectScreen::handleInput).
#if UI_HAS_JOYSTICK
class MsgComposeScreen : public UIScreen {
  UITask*   _task;
  UIScreen* _channel_select;  // accessible for ChannelSelectScreen::setCompose() (set in constructor)
  uint8_t   _channel_idx;
  bool      _direct = false;          // 2.4: direct message to a favourite instead of a channel
  bool      _reply = false;           // 2.4: answer from the messages: afterwards back there
  uint8_t   _dm_key[PUB_KEY_SIZE];
  char      _dm_name[33];

  char    _text[21];   // max 20 characters + terminator
  uint8_t _text_len;
  uint8_t _row;
  uint8_t _col;

  // keyboard layout - 4 rows
  // '_' = SPACE, '<' = BACKSPACE, '~' = SEND key
  static const char* const ROWS[4];
  static const uint8_t ROW_LENS[4];

  void _doSend() {
    if (_text_len == 0) {
      _task->showAlert("Empty!", 1000);
      return;
    }
    if (_direct) {   // retried like the app; the details page shows the state
      if (_task->startDirectMessage(_dm_key, _text)) _task->notify(UIEventType::ack);
      else _task->showAlert("Still sending", 1500);
      _task->returnFromDirect();
      return;
    }
    if (the_mesh.sendChannelMessage(_channel_idx, _text)) {
      _task->notify(UIEventType::ack);
      _task->showAlert("Sent!", 1500);
    } else {
      _task->showAlert("Send failed!", 2000);
    }
    if (_reply) _task->returnFromDirect(); else _task->gotoMsgFilter();
  }

public:
  MsgComposeScreen(UITask* task, UIScreen* channel_select)
    : _task(task), _channel_select(channel_select),
      _channel_idx(0), _text_len(0), _row(1), _col(0) {
    _text[0] = 0;
  }

  void resetChannelReply(uint8_t channel_idx) {
    reset(channel_idx);
    _reply = true;
  }

  void resetDirect(const uint8_t* pub_key, const char* name) {
    reset(0);
    _direct = true;
    _reply = true;
    memcpy(_dm_key, pub_key, PUB_KEY_SIZE);
    strncpy(_dm_name, name, sizeof(_dm_name) - 1);
    _dm_name[sizeof(_dm_name) - 1] = 0;
  }

  void reset(uint8_t channel_idx) {
    _direct = false;
    _reply = false;
    _channel_idx = channel_idx;
    _text[0] = 0;
    _text_len = 0;
    _row = 1;  // start on QWERTY row
    _col = 0;
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    // title: channel name
    ChannelDetails ch;
    char name[33] = "?", title[40];
    if (_direct) snprintf(name, sizeof(name), "%s", _dm_name);
    else if (the_mesh.getChannel(_channel_idx, ch)) fmDisplayName(name, sizeof(name), ch.name);
    snprintf(title, sizeof(title), FM_T("To %s"), name);
    FmArea a = fmSubFrame(c, f, _task, title, nullptr, 0);
    fmDrawKeyboard(c, f, a, ROWS, 4, _row, _col, _text, 20);
    return 5000;   // redrawn after every key anyway
  }

  bool handleInput(char c) override {
    if (c == KEY_PREV) {
      _row = (_row + 3) % 4;
      if (_col >= ROW_LENS[_row]) _col = ROW_LENS[_row] - 1;
      return true;
    }
    if (c == KEY_NEXT) {
      _row = (_row + 1) % 4;
      if (_col >= ROW_LENS[_row]) _col = ROW_LENS[_row] - 1;
      return true;
    }
    if (c == KEY_LEFT) {
      _col = (_col + ROW_LENS[_row] - 1) % ROW_LENS[_row];
      return true;
    }
    if (c == KEY_RIGHT) {
      _col = (_col + 1) % ROW_LENS[_row];
      return true;
    }
    if (c == KEY_ENTER) {
      // insert character
      char ch_char = ROWS[_row][_col];
      if (ch_char == '_') {
        if (_text_len < 20) { _text[_text_len++] = ' '; _text[_text_len] = 0; }
      } else if (ch_char == '<') {
        if (_text_len > 0) { _text[--_text_len] = 0; }
      } else if (ch_char == '~') {
        _doSend();
      } else {
        if (_text_len < 20) { _text[_text_len++] = ch_char; _text[_text_len] = 0; }
      }
      return true;
    }
    if (c == KEY_SELECT) {
      // long joystick press = send
      _doSend();
      return true;
    }
    // Back key = cancel, return to ChannelSelectScreen
    if (c == KEY_BACK && _reply) {
      _task->returnFromDirect();
      return true;
    }
    if (c == KEY_BACK) {
      _task->gotoChannelSelect();
      return true;
    }
    return false;
  }
};

// keyboard data as static member
const char* const MsgComposeScreen::ROWS[4] = {
  "1234567890.",    // row 0: digits
  "QWERTYUIOP",    // row 1: QWERTY
  "ASDFGHJKL,",    // row 2: ASDF
  "ZXCVBNM_<~"     // row 3: ZXCV + SPACE + BACKSPACE + SEND
};
const uint8_t MsgComposeScreen::ROW_LENS[4] = { 11, 10, 10, 10 };

// ── Channel Select Screen (L1 only) ────────────────────────────────────────
// Shows available channels; user selects one before composing a message.
// MsgComposeScreen must already be defined (cast in handleInput).
class ChannelSelectScreen : public UIScreen {
  UITask*   _task;
  UIScreen* _compose;

  static const uint8_t MAX_CH = 10;
  uint8_t  _ch_indices[MAX_CH];
  char     _ch_names[MAX_CH][33];
  uint8_t  _ch_count;
  uint8_t  _cursor;

public:
  ChannelSelectScreen(UITask* task, UIScreen* compose)
    : _task(task), _compose(compose), _ch_count(0), _cursor(0) {}

  void setCompose(UIScreen* compose) { _compose = compose; }

  void loadChannels() {
    _ch_count = 0;
    _cursor = 0;
    for (int i = 0; i < MAX_GROUP_CHANNELS && _ch_count < MAX_CH; i++) {
      ChannelDetails ch;
      if (!the_mesh.getChannel(i, ch)) continue;
      if (ch.name[0] == 0) continue;
      _ch_indices[_ch_count] = (uint8_t)i;
      fmDisplayName(_ch_names[_ch_count], sizeof(_ch_names[_ch_count]), ch.name);
      _ch_count++;
    }
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    FmArea a = fmSubFrame(c, f, _task, "Select channel", FM_H_CHANSEL, FM_N(FM_H_CHANSEL));
    if (_ch_count == 0) {
      fmDrawEmpty(c, f, a, fmIcon16_comment_square, fmIcon8_comment_square, "No channels");
      return 5000;
    }
    const char* names[MAX_CH];
    for (uint8_t i = 0; i < _ch_count; i++) names[i] = _ch_names[i];
    fmDrawChannelSelect(c, f, a, names, _ch_count, _cursor);
    return 5000;
  }

  bool handleInput(char c) override {
    if (c == KEY_PREV) {
      if (_cursor > 0) _cursor--;
      return true;
    }
    if (c == KEY_NEXT) {
      if (_cursor < _ch_count - 1) _cursor++;
      return true;
    }
    if (c == KEY_ENTER && _ch_count > 0) {
      // Initialise MsgComposeScreen with the selected channel and open it
      if (_compose != NULL) {
        ((MsgComposeScreen*)_compose)->reset(_ch_indices[_cursor]);
        _task->setCurrScreen(_compose);
      }
      return true;
    }
    if (c == KEY_SELECT || c == KEY_BACK || c == KEY_LEFT) {
      _task->gotoMsgFilter();
      return true;
    }
    return false;
  }

  uint8_t getSelectedChannelIdx() const {
    if (_cursor < _ch_count) return _ch_indices[_cursor];
    return 0;
  }
};

#endif  // UI_HAS_JOYSTICK

// ── Group menu (opened by long press on the Group page) ───────────────────
// All favourites (list + details), GPS share, Off-Grid, Back.
// One button: press = next entry, hold = select, 2x = back. Joystick: up/down, OK, Back.
class OutdoorMenuScreen : public UIScreen {
  UITask*    _task;
  NodePrefs* _node_prefs;
  mesh::RTCClock* _rtc;

  enum MenuItem { FAVS = 0, TRACKING, BACK, COUNT };   // 2.4: Off-Grid moved to the Radio page
  uint8_t _cursor = 0;

public:
  OutdoorMenuScreen(UITask* task, NodePrefs* node_prefs, mesh::RTCClock* rtc)
    : _task(task), _node_prefs(node_prefs), _rtc(rtc), _cursor(0) {}

  void resetCursor() { _cursor = 0; }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    FmMenuItem items[COUNT] = {
      { "All favourites", &fmIcon16_star, &fmIcon8_star, FM_MENU_COUNT, fmLoadFavs(_rtc->getCurrentTime()), false },
      { "GPS share", &fmIcon16_fm_marker, &fmIcon8_fm_marker, FM_MENU_TOGGLE, 0, the_mesh.isAutoAdvertEnabled() },
      { "Back", &fmIcon16_chevron_left, &fmIcon8_chevron_left, FM_MENU_PLAIN, 0, false },
    };
    FmArea a = fmSubFrame(c, f, _task, "Group", FM_H_MENU, FM_N(FM_H_MENU));
    fmDrawMenu(c, f, a, items, COUNT, _cursor);
    return 5000;
  }

  bool handleInput(char c) override {
#if UI_HAS_JOYSTICK
    // Joystick: up/down navigates
    if (c == KEY_PREV) {
      _cursor = (_cursor + COUNT - 1) % COUNT;
      return true;
    }
    if (c == KEY_NEXT) {
      _cursor = (_cursor + 1) % COUNT;
      return true;
    }
    if (c == KEY_LEFT) {
      _task->gotoHomeScreen();
      return true;
    }
#else
    if (c == KEY_NEXT || c == KEY_RIGHT) {
      _cursor = (_cursor + 1) % COUNT;
      return true;
    }
    if (c == KEY_PREV || c == KEY_LEFT) {   // 2x = back
      _task->gotoHomeScreen();
      return true;
    }
#endif
    // select (one button: long press via handleLongPress, joystick: OK)
    if (c == KEY_ENTER || c == KEY_RIGHT) {
      switch ((MenuItem)_cursor) {
        case FAVS:
          if (fmLoadFavs(_rtc->getCurrentTime()) > 0) _task->gotoFavList();
          else _task->showAlert("No favourites", 1000);
          break;
        case TRACKING:
          the_mesh.setGPSAdvertEnabled(!the_mesh.isAutoAdvertEnabled());
          _task->notify(UIEventType::ack);
          break;
        case BACK:
          _task->gotoHomeScreen();
          break;
        default:
          break;
      }
      return true;
    }
    // Back key always returns to HomeScreen
    if (c == KEY_BACK) {
      _task->gotoHomeScreen();
      return true;
    }
    return false;
  }
};

#if FM_UI_SETTINGS
// ── Settings (2.5) ──────────────────────────────────────────────────────────
// Opened with a long press on the Settings page. One button: press = next entry, hold = next value
// of the entry, 2x = back. Every change is saved at once.
class SettingsScreen : public UIScreen {
  UITask*    _task;
  NodePrefs* _node_prefs;
  uint8_t _cursor = 0;

public:
  SettingsScreen(UITask* task, NodePrefs* node_prefs) : _task(task), _node_prefs(node_prefs) {}

  void resetCursor() { _cursor = 0; }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    FmMenuItem items[FM_SET_COUNT];
    FmSettingsValues v;
    fmSettingsItems(items, v, _node_prefs);
    FmArea a = fmSubFrame(c, f, _task, "Settings", FM_H_MENU, FM_N(FM_H_MENU));
    fmDrawMenu(c, f, a, items, FM_SET_COUNT, _cursor);
    return 5000;
  }

  bool handleInput(char c) override {
    if (c == KEY_NEXT || c == KEY_RIGHT) {
      _cursor = (_cursor + 1) % FM_SET_COUNT;
      return true;
    }
    if (c == KEY_PREV || c == KEY_LEFT || c == KEY_BACK) {   // 2x = back
      _task->gotoHomeScreen();
      return true;
    }
    if (c == KEY_ENTER) {   // long press, via handleLongPress
      switch (_cursor) {
        case FM_SET_SIDE:
          _node_prefs->side_btn_preset = fmNextSidePreset(_node_prefs->side_btn_preset);
          break;
        case FM_SET_HOLD:
          _node_prefs->side_btn_hold_ms = fmNextSideHoldMs(_node_prefs->side_btn_hold_ms);
          break;
        case FM_SET_LIGHT:
          _node_prefs->ui_backlight_delay = fmNextLightDelay(_node_prefs->ui_backlight_delay);
          break;
#ifdef PIN_BUZZER
        case FM_SET_KEY_TONE:
          _node_prefs->key_tone = !_node_prefs->key_tone;
          break;
        case FM_SET_MSG_TONE:
          _node_prefs->msg_tone = !_node_prefs->msg_tone;
          break;
#endif
        default:   // Back
          _task->gotoHomeScreen();
          return true;
      }
      the_mesh.savePrefs();
      _task->notify(UIEventType::ack);
      return true;
    }
    return false;
  }
};
#endif

// ── Favourites list and contact details (Group menu → All favourites) ─────
// Read only: everything the contact list knows. The selection follows the contact (key) when the
// order changes (distance, last heard).
class FavListScreen : public UIScreen {
  UITask* _task;
  mesh::RTCClock* _rtc;
  int _sel = 0;
  bool _info = false;
  uint8_t _key[4] = { 0, 0, 0, 0 };

  void keepKey() { if (_sel >= 0 && _sel < fm_num_favs) memcpy(_key, fm_fav_store[_sel].key, 4); }

public:
  FavListScreen(UITask* task, mesh::RTCClock* rtc) : _task(task), _rtc(rtc) {}

  void open() { _sel = 0; _info = false; fmLoadFavs(_rtc->getCurrentTime()); keepKey(); }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    int n = fmLoadFavs(_rtc->getCurrentTime(), _task);
    for (int i = 0; i < n; i++) if (memcmp(fm_fav_store[i].key, _key, 4) == 0) { _sel = i; break; }
    if (_sel >= n) _sel = n > 0 ? n - 1 : 0;
    if (n == 0) {
      FmArea a = fmSubFrame(c, f, _task, "Favourites", nullptr, 0);
      fmDrawEmpty(c, f, a, fmIcon16_star, fmIcon8_star, "No favourites yet");
    } else if (!_info) {
      FmArea a = fmSubFrame(c, f, _task, "Favourites", FM_H_FAVLIST, FM_N(FM_H_FAVLIST));
      fmDrawFavList(c, f, a, fm_favs, n, _sel, fm_favs_fix);
    } else {
      FmArea a = fmSubFrame(c, f, _task, fm_favs[_sel].name, FM_H_FAVINFO, FM_N(FM_H_FAVINFO));
      fmDrawFavInfo(c, f, a, fm_favs[_sel], fm_favs_fix);
    }
    return 5000;
  }

  bool handleInput(char c) override {
    int n = fm_num_favs;
#if UI_HAS_JOYSTICK
    if (c == KEY_NEXT && n > 0) { _sel = (_sel + 1) % n; keepKey(); return true; }
    if (c == KEY_PREV && n > 0) { _sel = (_sel + n - 1) % n; keepKey(); return true; }
    if ((c == KEY_ENTER || c == KEY_RIGHT) && !_info && n > 0) { _info = true; return true; }
    if (c == KEY_ENTER && _info && _sel < n) {   // OK = write a direct message
      _task->gotoComposeDirect(fm_fav_store[_sel].key, fm_favs[_sel].name, this);
      return true;
    }
    if (c == KEY_BACK || c == KEY_LEFT || c == KEY_SELECT) {
      if (_info) _info = false; else _task->gotoGroupMenu();
      return true;
    }
#else
    if ((c == KEY_NEXT || c == KEY_RIGHT) && n > 0) { _sel = (_sel + 1) % n; keepKey(); return true; }
    if (c == KEY_PREV || c == KEY_LEFT) {   // 2x = back
      if (_info) _info = false; else _task->gotoGroupMenu();
      return true;
    }
    if (c == KEY_ENTER && !_info && n > 0) { _info = true; return true; }   // hold = details
    if (c == KEY_ENTER && _info && _sel < n) {                              // hold = quick reply
      _task->gotoQuickReply(fm_fav_store[_sel].key, fm_favs[_sel].name, this);
      return true;
    }
#endif
    return false;
  }
};

// ── Quick replies (one-button boards: Group → All favourites → details → HOLD) ─
// Fixed texts in the language set in the Messages menu; press = next, hold = send, 2x = back.
class QuickReplyScreen : public UIScreen {
  UITask* _task;
  NodePrefs* _node_prefs;
  uint8_t _key[PUB_KEY_SIZE];
  char _name[33];
  int _sel = 0;
  int _channel = -1;   // >= 0: answer goes to this channel instead of a direct message

public:
  QuickReplyScreen(UITask* task, NodePrefs* prefs) : _task(task), _node_prefs(prefs) { _name[0] = 0; }

  void openChannel(uint8_t channel_idx, const char* name) {
    open(_key, name);
    _channel = channel_idx;
  }

  void open(const uint8_t* pub_key, const char* name) {
    _channel = -1;
    if (pub_key != _key) memcpy(_key, pub_key, PUB_KEY_SIZE);
    strncpy(_name, name, sizeof(_name) - 1);
    _name[sizeof(_name) - 1] = 0;
    _sel = 0;
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    char title[40];
    snprintf(title, sizeof(title), FM_T("To %s"), _name);
    FmMenuItem items[FM_QUICK_REPLY_COUNT];
    for (int i = 0; i < FM_QUICK_REPLY_COUNT; i++)
      items[i] = { fmQuickReply(_node_prefs->quick_reply_lang, i), &fmIcon16_comment_square, &fmIcon8_comment_square, FM_MENU_PLAIN, 0, false, nullptr };
#if UI_HAS_JOYSTICK
    FmArea a = fmSubFrame(c, f, _task, title, FM_H_MENU, FM_N(FM_H_MENU));
#else
    FmArea a = fmSubFrame(c, f, _task, title, FM_H_REPLY, FM_N(FM_H_REPLY));
#endif
    fmDrawMenu(c, f, a, items, FM_QUICK_REPLY_COUNT, _sel);
    return 5000;
  }

  bool handleInput(char c) override {
    if (c == KEY_NEXT || c == KEY_RIGHT) { _sel = (_sel + 1) % FM_QUICK_REPLY_COUNT; return true; }
#if UI_HAS_JOYSTICK
    if (c == KEY_PREV) { _sel = (_sel + FM_QUICK_REPLY_COUNT - 1) % FM_QUICK_REPLY_COUNT; return true; }
    if (c == KEY_BACK || c == KEY_LEFT) { _task->returnFromDirect(); return true; }
#else
    if (c == KEY_PREV || c == KEY_LEFT) { _task->returnFromDirect(); return true; }   // 2x = back
#endif
    if (c == KEY_ENTER) {   // hold (one button) / OK (joystick) = send
      const char* text = fmQuickReply(_node_prefs->quick_reply_lang, _sel);
      if (_channel >= 0) {   // channel: sent once, like a channel message from the keyboard
        if (the_mesh.sendChannelMessage((uint8_t)_channel, text)) { _task->notify(UIEventType::ack); _task->showAlert("Sent!", 1500); }
        else _task->showAlert("Send failed!", 2000);
      } else if (_task->startDirectMessage(_key, text)) _task->notify(UIEventType::ack);
      else _task->showAlert("Still sending", 1500);
      _task->returnFromDirect();
      return true;
    }
    return false;
  }
};

// ── SOS Alert Screen ──────────────────────────────────────────────────────
// Displayed when a !SOS message is received.
// Buzzer loops continuously until acknowledged by long press.
class SOSAlertScreen : public UIScreen {
  UITask*    _task;
  NodePrefs* _node_prefs;
  FmSosInfo  _sos;
  char _node_name[33];  // display name of the sender

public:
  SOSAlertScreen(UITask* task, NodePrefs* node_prefs)
    : _task(task), _node_prefs(node_prefs) {
    memset(&_sos, 0, sizeof(_sos));
    _node_name[0] = 0;
  }

  // text format: "NodeName: !SOS 48.7123,9.0012 bat64%" (sendSOS())
  void setAlert(const char* from, const char* text) {
    fmParseSosText(text, _sos);
    // fallback: channel name (#sos) if the text has no sender name
    fmDisplayName(_node_name, sizeof(_node_name), _sos.name[0] ? _sos.name : from);
  }

  void poll() override {
#ifdef PIN_BUZZER
    if (!_task->isBuzzerPlaying()) {
      _task->playSOSAlarm();  // restart siren when finished
    }
#endif
  }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    // where: distance only with our own fresh fix, otherwise the received coordinates
    char where[40];
    bool big = false;
    GpsCycle& gps = the_mesh.gpsCycle();
    if (!_sos.hasPos) {
      snprintf(where, sizeof(where), "%s", FM_T("no position"));
    } else if (gps.hasFreshFix()) {
      float d = calcDistance(gps.latitude() / 1000000.0, gps.longitude() / 1000000.0, _sos.lat, _sos.lon);
      fmDistance(where, sizeof(where), d < 0 ? 0 : (uint32_t)d);
      big = true;
    } else {
      snprintf(where, sizeof(where), "%.4f, %.4f", _sos.lat, _sos.lon);
    }
    fmDrawSosAlarm(c, f, _node_name, where, _sos.batt, big, FM_IN == FM_INPUT_JOYSTICK);
    return 2000;
  }

  bool handleInput(char c) override {
    if (c == KEY_ENTER || c == KEY_BACK) {
      // Acknowledge: stop buzzer, return to home
      _task->stopBuzzer();
      _task->gotoHomeScreen();
      return true;
    }
    return false;
  }
};

// ── SOS Send Screen ───────────────────────────────────────────────────────
// Opened by long press on the SOS page.
// Two states: idle → confirmation → send
class SOSSendScreen : public UIScreen {
  UITask*    _task;
  NodePrefs* _node_prefs;
  bool _confirm;  // false = idle, true = confirmation

public:
  SOSSendScreen(UITask* task, NodePrefs* node_prefs)
    : _task(task), _node_prefs(node_prefs), _confirm(false) {}

  void resetState() { _confirm = false; }

  int render(DisplayDriver& display) override {
    FmCanvas c = fmBegin(display);
    FmFonts f = fmFontsFor(c);
    FmArea a = _confirm ? fmSubFrame(c, f, _task, "Send SOS 2/2", FM_H_SOS2, FM_N(FM_H_SOS2))
                        : fmSubFrame(c, f, _task, "Send SOS 1/2", FM_H_SOS1, FM_N(FM_H_SOS1));
    fmDrawSosSend(c, f, a, _confirm, the_mesh.gpsCycle().hasFreshFix());
    return 5000;
  }

  bool handleInput(char c) override {
    // Back key: always return to HomeScreen (without sending)
    if (c == KEY_BACK) {
      _confirm = false;
      _task->gotoHomeScreen();
      return true;
    }
    if (!_confirm) {
      if (c == KEY_SELECT) {
        _confirm = true;
        return true;
      }
      if (c == KEY_ENTER || c == KEY_NEXT || c == KEY_PREV) {
        _confirm = false;
        _task->gotoHomeScreen();
        return true;
      }
    } else {
      if (c == KEY_SELECT) {
        _confirm = false;
        if (the_mesh.sendSOS()) {
          _task->notify(UIEventType::ack);
          _task->showAlert("SOS sent!", 2000);
#ifdef PIN_GPS_SWITCH
          // SOS switched the GPS setting on, but the hardware switch has priority
          if (!GpsCycle::hardwareSwitchOn()) _task->showAlertNext("GPS switch is off!", 4000);
#endif
        } else {
          _task->showAlert("No SOS channel!", 2000);
        }
        _task->gotoHomeScreen();
        return true;
      }
      if (c == KEY_ENTER || c == KEY_NEXT || c == KEY_PREV) {
        _confirm = false;
        return true;
      }
    }
    return false;
  }
};

void UITask::begin(DisplayDriver* display, SensorManager* sensors, NodePrefs* node_prefs, MultiSerialInterface* serial,
                   BaseChatMesh* mesh, uint32_t ble_pin, const char* ver, const char* build_date) {
  (void)mesh; (void)ble_pin; (void)ver; (void)build_date;   // FieldMesh UI uses the_mesh / FieldMeshVersion.h
  _display = display;
  _sensors = sensors;
  _interfaceManager = serial;
  the_mesh.setFieldMeshUi(this);   // FieldMesh: onClockAdjusted
  _node_prefs = node_prefs;
  _auto_off = millis() + autoOffMs();

#if defined(PIN_USER_BTN)
  user_btn.begin();
#endif
#if defined(PIN_USER_BTN_ANA)
  analog_btn.begin();
#endif
#if defined(BACKLIGHT_BTN)
  backlight_btn.begin();
#endif


  if (_display != NULL) {
    _display->turnOn(_node_prefs->ui_max_partial);
  }

#ifdef PIN_BUZZER
  buzzer.begin();
  buzzer.quiet(_node_prefs->buzzer_quiet);
  _buzzer_quiet_pref = _node_prefs->buzzer_quiet;
  if (_node_prefs->key_tone) buzzer.startup();   // upstream startup tune (respects buzzer_quiet); 2.5: key tone setting
#endif

#ifdef DISP_BACKLIGHT
  // Backlight off at boot. Initialise PIN_BUTTON2 as toggle button.
  // The correct pin value comes from variant.h of the respective device.
  #ifdef PIN_BUTTON2
  pinMode(PIN_BUTTON2, INPUT_PULLUP);
  #endif
  pinMode(DISP_BACKLIGHT, OUTPUT);
  digitalWrite(DISP_BACKLIGHT, LOW);
  _backlight_on = false;
  #ifdef PIN_BUTTON2
  _btn2_was_pressed = false;
  #endif
  _backlight_initialized = false;
#endif

#ifdef PIN_VIBRATION
  vibration.begin();
#endif

  ui_started_at = millis();
  _alert_expiry = 0;
  _alert_next[0] = 0;
  _alert_next_ms = 0;

  splash = new SplashScreen(this);
  home = new HomeScreen(this, &rtc_clock, sensors, node_prefs);
  msg_history = new MsgHistoryScreen(this, &rtc_clock);
  msg_filter  = new MsgFilterScreen(this, msg_history, node_prefs);
  fav_preview = new FavPreviewScreen(this, &rtc_clock);
  outdoor_menu = new OutdoorMenuScreen(this, node_prefs, &rtc_clock);
#if FM_UI_SETTINGS
  settings = new SettingsScreen(this, node_prefs);
#endif
  fav_list     = new FavListScreen(this, &rtc_clock);
  quick_reply  = new QuickReplyScreen(this, node_prefs);
  sos_alert = new SOSAlertScreen(this, node_prefs);
  sos_send  = new SOSSendScreen(this, node_prefs);
#if UI_HAS_JOYSTICK
  // channel_select is created first as a placeholder, then linked with compose.
  // MsgComposeScreen receives channel_select as back-reference for navigation.
  channel_select = new ChannelSelectScreen(this, NULL);  // set the compose reference below
  msg_compose    = new MsgComposeScreen(this, channel_select);
  ((ChannelSelectScreen*)channel_select)->setCompose(msg_compose);
#endif
#if FM_UI_TESTPATTERN
  splash = new FmTestPatternScreen(this);   // FieldMesh 2.4: frame buffer check instead of the boot screen
#endif
  setCurrScreen(splash);
}

void UITask::showAlert(const char* text, int duration_millis) {
  strcpy(_alert, text);
  _alert_expiry = millis() + duration_millis;
}

// second alert, shown when the current one expires (e.g. "SOS sent!" -> hint)
void UITask::showAlertNext(const char* text, int duration_millis) {
  strncpy(_alert_next, text, sizeof(_alert_next) - 1);
  _alert_next[sizeof(_alert_next) - 1] = 0;
  _alert_next_ms = duration_millis;
}

void UITask::notify(UIEventType t) {
#if defined(PIN_BUZZER)
switch(t){
  // 2.5: message and key tones can be switched off separately (Settings page). The SOS alarm
  // does not come through here (triggerSOS / playSOSAlarm), so it always sounds.
  case UIEventType::contactMessage:
    // gemini's pick
    if (_node_prefs->msg_tone) buzzer.play("MsgRcv3:d=4,o=6,b=200:32e,32g,32b,16c7");
    break;
  case UIEventType::channelMessage:
    if (_node_prefs->msg_tone) buzzer.play("kerplop:d=16,o=6,b=120:32g#,32c#");
    break;
  case UIEventType::ack:
    if (_node_prefs->key_tone) buzzer.play("ack:d=32,o=8,b=120:c");
    break;
  case UIEventType::roomMessage:
  case UIEventType::newContactMessage:
  case UIEventType::none:
  default:
    break;
}
#endif

#ifdef PIN_VIBRATION
  // Trigger vibration for all UI events except none
  if (t != UIEventType::none) {
    vibration.trigger();
  }
#endif
}


// ── MyMesh::Listener ───────────────────────────────────────────────────────
// MyMesh does not know the UI. FieldMesh's display decisions (message history,
// SOS, favourites, online counter) are made here.

void UITask::onMessageRecv(mesh::Packet *pkt, const ContactInfo &from, uint8_t txt_type, uint32_t sender_timestamp, const char* text) {
  // we only want to show text messages on display, not cli data (incl. TXT_TYPE_CLI_COMMAND)
  if (!(txt_type == TXT_TYPE_PLAIN || txt_type == TXT_TYPE_SIGNED_PLAIN)) return;

  uint8_t path_len = pkt->isRouteFlood() ? pkt->getPathHashCount() : 0xFF;   // hops, not path bytes (upstream fix)

  // newMsg() only when app is NOT connected.
  // When connected, messages are handled on the phone — do not add to display history.
  // But always update the active node counter so incoming messages are counted while connected.
  if (!hasConnection()) {
    bool is_fav = (from.flags & 0x01) != 0;
    // always tag direct messages as [DM] - addMessage()/setMessage() only recognise
    // direct-routed DMs (path_len 0xFF), flood-routed DMs would be shown as [CH]
    newMsg(path_len, from.name, text, _msgcount, is_fav, "[DM]", from.id.pub_key);
    notify(UIEventType::contactMessage);
  } else {
    // App is connected: update active node counter only (no display history)
    updateOnlineNode(from.name, rtc_clock.getCurrentTime());
  }
}

void UITask::onChannelMessageRecv(mesh::Packet *pkt, ChannelDetails& channel_details, const char* text) {
  uint8_t path_len = pkt->isRouteFlood() ? pkt->getPathHashCount() : 0xFF;   // hops, not path bytes (upstream fix)
  const char* channel_name = channel_details.name;

  if (!hasConnection()) {
    notify(UIEventType::channelMessage);
  }

  // SOS detection - "!SOS" anywhere in the text (MeshCore puts the node name in front)
  // only in the SOS channel (where sendSOS() sends) - "!SOS" in Public etc. is a normal message
  if (strstr(text, "!SOS") != NULL && MyMesh::isSosChannel(channel_name)) {
    triggerSOS(channel_name, text);
    return;  // do not call newMsg() — SOSAlertScreen takes priority
  }

  // extract sender name for display and online node cache
  // everything before ": " in the text — e.g. "Alice | Region: Hello" -> "Alice | Region"
  char sender_name[33];
  const char* display_name = MyMesh::extractSenderName(text, sender_name, sizeof(sender_name))
                             ? sender_name : channel_name;
  if (!hasConnection()) {
    newMsg(path_len, display_name, text, _msgcount, the_mesh.isSenderFavorite(text), channel_name);
  } else {
    // App is connected: update active node counter only (no display history)
    updateOnlineNode(display_name, rtc_clock.getCurrentTime());
  }
}

void UITask::onQueueSizeChanged(int msgcount) {
  // called by MyMesh on CMD_SYNC_NEXT_MESSAGE -
  // also called after every queued message, msgRead() only acts on msgcount == 0
  msgRead(msgcount);
}

void UITask::onDiscoveredContact(ContactInfo &contact, bool is_new, uint8_t path_len, const uint8_t* path) {
  if (!hasConnection()) {
    notify(UIEventType::newContactMessage);
  }
  // Advert received: redraw the Recent or Group page if the display is on.
  // Adverts never wake the display or extend its auto-off time: with many nodes
  // around they arrive constantly. A dark page is drawn with fresh data on the next key press.
  // No hasConnection() check — refresh even when phone is connected
  // (MyMesh has already updated advert_paths[] before calling the listener)
  if (isOnRecentOrTrackingPage() && _display != NULL && _display->isOn()) {
    _next_refresh = 100;
  }
}

void UITask::onControlDataRecv(const mesh::Packet* packet) {
#if UI_DISCOVER_SCREEN
  if (packet->payload_len >= 14 && (packet->payload[0] & 0xF0) == CTL_TYPE_NODE_DISCOVER_RESP) {
    ((HomeScreen *) home)->handleDiscoverResponse(packet);
    // refresh discovery page right away when it is visible
    if (curr == home && ((HomeScreen *) home)->isOnDiscoveryPage()) {
      refreshDisplay();
    }
  }
#endif
}

// (issue #23) RTC was corrected (app time sync / GPS) — shift all timestamps stored by the UI
// (MyMesh shifts advert_paths[] itself before calling this)
void UITask::onClockAdjusted(int32_t delta_secs) {
  ((MsgHistoryScreen*) msg_history)->shiftTimestamps(delta_secs);
  ((FavPreviewScreen*) fav_preview)->shiftTimestamps(delta_secs);
  for (int i = 0; i < ONLINE_CACHE_SIZE; i++) {
    if (_online_nodes[i].name[0] != 0) shiftTimestamp(_online_nodes[i].last_seen, delta_secs);
  }
  shiftTimestamp(_latest_fav_time, delta_secs);
  _next_refresh = 100;  // re-render with corrected relative times
}

void UITask::msgRead(int msgcount) {
  _msgcount = msgcount;
  if (msgcount == 0) {
    // App has fully drained the sync queue — also clear history in RAM.
    // Messages read via the app should not remain on the display.
    ((MsgHistoryScreen*) msg_history)->clearAll();  // also resets _num_unread via setUnreadCount(0)
    _latest_fav_name[0] = 0;  //resets the favourite cache on app sync
    _latest_fav_time = 0;
    
    gotoHomeScreen();
  }
}

void UITask::newMsg(uint8_t path_len, const char* from_name, const char* text, int msgcount, bool is_favorite, const char* channel_name,
                    const uint8_t* sender_key) {
  _msgcount = msgcount;

  // do not interrupt SOS alarm with normal messages
  if (curr == sos_alert) return;

  // store the message in the history.
  // addMessage() calls setUnreadCount(num_total) — _num_unread is set there.
  // newMsg() is only called while the app is NOT connected.
  // 2.4: replies go back where the message came from (channel, or direct message to the sender)
  int ch_idx = sender_key ? -1 : fmChannelIndexByName(channel_name);
  ((MsgHistoryScreen*) msg_history)->addMessage(path_len, from_name, text, is_favorite, channel_name, sender_key, ch_idx);

  // Update online node cache — from_name is always the node name at this point
  // (channel messages: MyMesh resolves the sender name before calling newMsg)
  if (from_name && from_name[0] != 0) {
    updateOnlineNode(from_name, rtc_clock.getCurrentTime());
  }

  // Update favourite cache for HomeScreen FIRST page
  if (is_favorite) {
    strncpy(_latest_fav_name, from_name, sizeof(_latest_fav_name) - 1);
    _latest_fav_name[sizeof(_latest_fav_name) - 1] = 0;
    _latest_fav_time = rtc_clock.getCurrentTime();
  }

  // favourite popup — always open on a favourite message.
  // Also when phone is connected (user may not be looking at the phone).
  // FavPreviewScreen always overwrites the last entry (no buffer).
  // Dismissing deletes nothing - the message stays in the history.
  // Exception: if history or filter screen is already active → show alert only, no popup switch.
  if (is_favorite) {
    ((FavPreviewScreen*) fav_preview)->setMessage(path_len, from_name, text, channel_name, sender_key, ch_idx);
    if (curr != msg_history && curr != msg_filter) {
      setCurrScreen(fav_preview);
    } else {
      showAlert("+1 fav", 1500);
    }
  } else if (curr == msg_history) {
    // Non-favourite, but history screen is open: show brief alert
    showAlert("+1 new", 1500);
  }

  // display refresh logic
  if (_display != NULL) {
    if (!_display->isOn() && !hasConnection()) {
      _display->turnOn(_node_prefs->ui_max_partial);
#ifdef DISP_BACKLIGHT
      digitalWrite(DISP_BACKLIGHT, _backlight_on ? HIGH : LOW);
#endif
    }
    if (_display->isOn()) {
      _auto_off = millis() + autoOffMs();
      _next_refresh = 100;
      if (_node_prefs->ui_backlight_on_msgs) {
        _backlight_off = millis() + _node_prefs->ui_backlight_delay * 1000;
      }
    }
  }
}

#if UI_HAS_JOYSTICK
// joystick locked: ignore it, except a press just after Back double click (unlock) - upstream v1.19
int UITask::handleLocked(int ev, char key) {
  if (ev == BUTTON_EVENT_NONE) return ev;
  if (ev == BUTTON_EVENT_LONG_PRESS && millis() - ui_started_at < 8000) return ev;  // keep CLI rescue
  if (_display != NULL && _display->isOn()) {   // if the screen is off, leave it off
    if (key == KEY_ENTER && ev == BUTTON_EVENT_CLICK && millis() < _unlock_until) {
      lockButtons(false);
    } else {
      checkDisplayOn(0);
      showAlert(FM_T("Locked: Back x2"), 1200);
    }
  }
  return BUTTON_EVENT_NONE;
}

// not saved: a restart always unlocks (as upstream)
void UITask::lockButtons(bool lock) {
  _buttons_locked = lock;
  _unlock_until = 0;
  checkDisplayOn(0);
  showAlert(lock ? FM_T("Keys locked") : FM_T("Unlocked"), 800);
}
#endif

void UITask::updateOnlineNode(const char* name, uint32_t timestamp) {
  if (!name || name[0] == 0) return;

  // already present? -> update timestamp
  for (int i = 0; i < ONLINE_CACHE_SIZE; i++) {
    if (_online_nodes[i].name[0] != 0 &&
        strncmp(_online_nodes[i].name, name, sizeof(_online_nodes[i].name) - 1) == 0) {
      _online_nodes[i].last_seen = timestamp;
      return;
    }
  }

  // new entry: find free slot
  for (int i = 0; i < ONLINE_CACHE_SIZE; i++) {
    if (_online_nodes[i].name[0] == 0) {
      strncpy(_online_nodes[i].name, name, sizeof(_online_nodes[i].name) - 1);
      _online_nodes[i].name[sizeof(_online_nodes[i].name) - 1] = 0;
      _online_nodes[i].last_seen = timestamp;
      return;
    }
  }

  // cache full: overwrite oldest entry
  int oldest_idx = 0;
  for (int i = 1; i < ONLINE_CACHE_SIZE; i++) {
    if (_online_nodes[i].last_seen < _online_nodes[oldest_idx].last_seen) {
      oldest_idx = i;
    }
  }
  strncpy(_online_nodes[oldest_idx].name, name, sizeof(_online_nodes[oldest_idx].name) - 1);
  _online_nodes[oldest_idx].name[sizeof(_online_nodes[oldest_idx].name) - 1] = 0;
  _online_nodes[oldest_idx].last_seen = timestamp;
}

int UITask::countOnlineNodes(uint32_t now, uint32_t window_secs) const {
  int count = 0;
  for (int i = 0; i < ONLINE_CACHE_SIZE; i++) {
    if (_online_nodes[i].name[0] == 0) continue;
    uint32_t age = (now >= _online_nodes[i].last_seen)
                   ? (now - _online_nodes[i].last_seen)
                   : 0;
    if (age <= window_secs) count++;
  }
  return count;
}

int UITask::countOnlineNodesExcluding(uint32_t now, uint32_t window_secs,
                                       const AdvertPath* adv_buf, int adv_count) const {
  int count = 0;
  for (int i = 0; i < ONLINE_CACHE_SIZE; i++) {
    if (_online_nodes[i].name[0] == 0) continue;
    uint32_t age = (now >= _online_nodes[i].last_seen)
                   ? (now - _online_nodes[i].last_seen) : 0;
    if (age > window_secs) continue;

    // Skip this entry if the same node is already counted via a fresh advert
    bool in_adv = false;
    for (int j = 0; j < adv_count && !in_adv; j++) {
      if (adv_buf[j].name[0] == 0) continue;
      uint32_t adv_age = (now >= adv_buf[j].recv_timestamp)
                         ? (now - adv_buf[j].recv_timestamp) : 0;
      if (adv_age > window_secs) continue;
      if (strncmp(_online_nodes[i].name, adv_buf[j].name,
                  sizeof(_online_nodes[i].name) - 1) == 0) {
        in_adv = true;
      }
    }
    if (!in_adv) count++;
  }
  return count;
}

void UITask::userLedHandler() {
#ifdef PIN_STATUS_LED
  int cur_time = millis();
  if (cur_time > next_led_change) {
    if (led_state == 0) {
      led_state = 1;
      if (_msgcount > 0) {
        last_led_increment = LED_ON_MSG_MILLIS;
      } else {
        last_led_increment = LED_ON_MILLIS;
      }
      next_led_change = cur_time + last_led_increment;
    } else {
      led_state = 0;
      next_led_change = cur_time + LED_CYCLE_MILLIS - last_led_increment;
    }
    digitalWrite(PIN_STATUS_LED, led_state == LED_STATE_ON);
  }
#endif
}

void UITask::setCurrScreen(UIScreen* c) {
  curr = c;
  _next_refresh = 100;
}

/*
  hardware-agnostic pre-shutdown activity should be done here
*/
void UITask::shutdown(bool restart){

  #ifdef PIN_BUZZER
  /* note: we have a choice here -
     we can do a blocking buzzer.loop() with non-deterministic consequences
     or we can set a flag and delay the shutdown for a couple of seconds
     while a non-blocking buzzer.loop() plays out in UITask::loop()
  */
  buzzer.shutdown();
  uint32_t buzzer_timer = millis(); // fail-safe shutdown
  while (buzzer.isPlaying() && (millis() - 2500) < buzzer_timer)
    buzzer.loop();

  #endif // PIN_BUZZER

  if (restart) {
    _board->reboot();
  } else {
    // upstream: clear the screen, then power off board incl. radio, display, GPS and components
    if (_display != NULL) {
      _display->forceFullRefresh();
      _display->clear();
      _display->endFrame();
    }
    _board->powerOff();
  }
}

bool UITask::isButtonPressed() const {
#ifdef PIN_USER_BTN
  return user_btn.isPressed();
#else
  return false;
#endif
}

void UITask::loop() {
  char c = 0;
#if UI_HAS_JOYSTICK
  int ev = user_btn.check();
  if (_buttons_locked) ev = handleLocked(ev, KEY_ENTER);
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_ENTER);       // short = confirm selection (in menus)
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
    c = handleLongPress(KEY_ENTER);      // long = context action (open menu, SOS etc.)
  }
  ev = joystick_up.check();
  if (_buttons_locked) ev = handleLocked(ev, KEY_PREV);
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_PREV);        // up = previous entry in menu
  }
  ev = joystick_down.check();
  if (_buttons_locked) ev = handleLocked(ev, KEY_NEXT);
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_NEXT);        // down = next entry in menu
  }
  ev = joystick_left.check();
  if (_buttons_locked) ev = handleLocked(ev, KEY_LEFT);
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_LEFT);        // left = previous page
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
    c = handleLongPress(KEY_LEFT);
  }
  ev = joystick_right.check();
  if (_buttons_locked) ev = handleLocked(ev, KEY_RIGHT);
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_RIGHT);       // right = next page
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
    c = handleLongPress(KEY_RIGHT);
  }
  ev = back_btn.check();
  if (_buttons_locked && ev != BUTTON_EVENT_NONE
      && ev != BUTTON_EVENT_TRIPLE_CLICK) {   // buzzer toggle still works while locked
    checkDisplayOn(0);
    if (ev == BUTTON_EVENT_DOUBLE_CLICK) {    // unlock needs a joystick press within 3 s
      _unlock_until = millis() + 3000;
      showAlert(FM_T("Now press joystick"), 3000);
    } else {
      showAlert(FM_T("Locked: Back x2"), 1200);
    }
  } else if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_BACK);       // single press = back navigation
  } else if (ev == BUTTON_EVENT_DOUBLE_CLICK) {
    lockButtons(true);                  // 2x = lock the joystick (pocket), as upstream
  } else if (ev == BUTTON_EVENT_TRIPLE_CLICK) {
    c = handleTripleClick(KEY_SELECT);  // 3x = buzzer toggle
  }
#elif defined(PIN_USER_BTN)
  int ev = user_btn.check();
  #ifdef UI_HAS_NAV_INPUT
  // upstream: devices with separate navigation input (rotary etc.)
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_ENTER);
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
    display.turnOff();
  } else if (ev == BUTTON_EVENT_DOUBLE_CLICK) {
    c = handleDoubleClick(KEY_SELECT);
  } else if (ev == BUTTON_EVENT_TRIPLE_CLICK) {
    c = handleTripleClick(KEY_SELECT);
  }
  #else
  if (ev == BUTTON_EVENT_CLICK) {
    c = checkDisplayOn(KEY_NEXT);
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
    c = handleLongPress(KEY_ENTER);
  } else if (ev == BUTTON_EVENT_DOUBLE_CLICK) {
    c = handleDoubleClick(KEY_PREV);
  } else if (ev == BUTTON_EVENT_TRIPLE_CLICK) {
    c = handleTripleClick(KEY_SELECT);
  }
  #endif
#endif
#if defined(UI_HAS_ROTARY_INPUT)
  RotaryInputEvent rotaryEv = rotary_input.poll();
  if (c == 0 && _display != NULL && _display->isOn()) {
    if (rotaryEv == RotaryInputEvent::Next) {
      c = KEY_NEXT;
    } else if (rotaryEv == RotaryInputEvent::Prev) {
      c = KEY_PREV;
    }
  }
#endif
#if defined(PIN_USER_BTN_ANA)
  if (abs(millis() - _analogue_pin_read_millis) > 10) {
    int ev = analog_btn.check();
    if (ev == BUTTON_EVENT_CLICK) {
      c = checkDisplayOn(KEY_NEXT);
    } else if (ev == BUTTON_EVENT_LONG_PRESS) {
      c = handleLongPress(KEY_ENTER);
    } else if (ev == BUTTON_EVENT_DOUBLE_CLICK) {
      c = handleDoubleClick(KEY_PREV);
    } else if (ev == BUTTON_EVENT_TRIPLE_CLICK) {
      c = handleTripleClick(KEY_SELECT);
    }
    _analogue_pin_read_millis = millis();
  }
#endif
#if defined(BACKLIGHT_BTN)
  // backlight button as upstream (v1.19): wakes the screen, light stays on for ui.backlight_delay,
  // double click = full e-ink refresh (clears ghosting), triple click = screen off.
  // FieldMesh 2.5: what a short and a long press do comes from the light button preset
  // (SideButton.h, Settings page); preset 0 is the upstream behaviour.
  const uint8_t side_preset = _node_prefs->side_btn_preset;
  const bool side_lights = fmSidePresetLightsOnPress(side_preset);
  {
    // Press start and long press are tracked here, before MomentaryButton::check(): its long press
    // time is fixed in the variant's target.cpp, and the screen state must be read before the block
    // below switches the screen on.
    bool down = backlight_btn.isPressed();
    if (down && !_side_down) {
      _side_down_at = millis();
      _side_woke = _display != NULL && !_display->isOn();
      _side_hold_done = false;
      _side_no_peek = false;
    }
    _side_down = down;
    const FmSideAction hold = fmSidePreset(side_preset).hold;
    // a "Light" long press needs no action: the light is already on while the button is held
    if (down && !_side_hold_done && hold != FM_SIDE_LIGHT
        && millis() - _side_down_at >= fmSideHoldMs(_node_prefs->side_btn_hold_ms)) {
      _side_hold_done = true;
      backlight_btn.cancelClick();   // the release must not count as a short press as well
      char k = runSideAction(hold);
      if (c == 0) c = k;
    }
  }
  if (millis() > next_backlight_btn_check) {
    if (backlight_btn.isPressed()) {
      if (_display != NULL && !_display->isOn()) {
        _display->turnOn(_node_prefs->ui_max_partial);
        _next_refresh = 0;
      }
      _auto_off = millis() + autoOffMs();
      if (side_lights && !_side_no_peek) {
        _backlight_off = millis() + _node_prefs->ui_backlight_delay * 1000; // extend auto_off for backlight
      }
    }
    next_backlight_btn_check = millis() + 100;
  }
  int bev = backlight_btn.check();
  if (bev == BUTTON_EVENT_CLICK) {
    char k = runSideAction(fmSidePreset(side_preset).press);
    if (c == 0) c = k;
  } else if (_display != NULL && bev == BUTTON_EVENT_DOUBLE_CLICK) {
    _display->forceFullRefresh();
    _next_refresh = 0;
  } else if (_display != NULL && bev == BUTTON_EVENT_TRIPLE_CLICK) {
    _display->turnOff(true);
    _backlight_off = 0;
    _side_steady = false;   // screen off: steady light off too
  }
  {
    bool backlight_state;
    if (_side_steady) {
      backlight_state = true;                       // steady light (preset) wins over ui.backlight_delay
    } else if (_node_prefs->ui_backlight_delay == -1) {
      backlight_state = true;                       // always on
    } else if (_node_prefs->ui_backlight_delay < -1) {
      backlight_state = false;                      // always off
    } else if (_node_prefs->ui_backlight_delay == 0) {
      // only while pressed, and only in presets where pressing gives light
      backlight_state = side_lights && !_side_no_peek && backlight_btn.isPressed();
    } else {
      backlight_state = (millis() < _backlight_off);
    }
  #if defined(DISP_BACKLIGHT)
    digitalWrite(DISP_BACKLIGHT, backlight_state);
  #elif defined(EXP_PIN_BACKLIGHT)
    expander.digitalWrite(EXP_PIN_BACKLIGHT, backlight_state);
  #endif
  }
#endif

#if defined(DISP_BACKLIGHT) && !defined(BACKLIGHT_BTN)
  // On first loop() call ensure backlight is really off.
  // (GxEPD turnOn() may have turned it on during boot)
  // This block is only active when BACKLIGHT_BTN is not defined —
  // devices with BACKLIGHT_BTN use the block above.
  if (!_backlight_initialized) {
    digitalWrite(DISP_BACKLIGHT, LOW);
    _backlight_initialized = true;
  }

  // PIN_BUTTON2 as backlight toggle — only if the button is present on the device.
  // INPUT_PULLUP: LOW = pressed, HIGH = released
  #ifdef PIN_BUTTON2
  bool btn2_state = (digitalRead(PIN_BUTTON2) == LOW);
  if (btn2_state && !_btn2_was_pressed) {
    _backlight_on = !_backlight_on;
    digitalWrite(DISP_BACKLIGHT, _backlight_on ? HIGH : LOW);
  }
  _btn2_was_pressed = btn2_state;
  #endif

#endif

  if (c != 0 && curr) {
    curr->handleInput(c);
    _auto_off = millis() + autoOffMs();   // extend auto-off timer
    if (_node_prefs->ui_backlight_on_keys) {
      _backlight_off = millis() + _node_prefs->ui_backlight_delay * 1000;
    }
    _next_refresh = 100;  // trigger refresh
  }

  userLedHandler();
  dmLoop();   // FieldMesh 2.4: retries of a direct message written on the device

#ifdef PIN_BUZZER
  if (buzzer.isPlaying()) {
    buzzer.loop();
  } else if (_node_prefs->buzzer_quiet != _buzzer_quiet_pref) {
    // "set buzzer on|off" (companion CLI) changed the setting: follow it without a reboot
    _buzzer_quiet_pref = _node_prefs->buzzer_quiet;
    buzzer.quiet(_buzzer_quiet_pref);
  }
#endif

  if (curr) curr->poll();

  // GPS/Tracking page on screen -> keep the GPS running (+60 s after leaving/display off)
  if (_display != NULL && _display->isOn() && curr == home
      && (((HomeScreen*)home)->isOnTrackingPage() || ((HomeScreen*)home)->isOnGpsPage())) {
    the_mesh.gpsCycle().keepAwake(GpsCycle::KEEP_AWAKE_PAGE_MS);
  }

  if (_alert_next[0] && millis() >= _alert_expiry) {   // queued second alert
    showAlert(_alert_next, _alert_next_ms);
    _alert_next[0] = 0;
    _next_refresh = 0;
  }

  if (_display != NULL && _display->isOn()) {
    if (millis() >= _next_refresh && curr) {
      _display->startFrame();
      fm_drawn = false;
      int delay_millis = curr->render(*_display);
      if (fm_drawn) {
        // FieldMesh 2.4: the screen drew into the frame buffer - add the toast, then one blit
        FmCanvas fc(fm_buf, fm_w, fm_h);
        if (millis() < _alert_expiry) {
          fmDrawToast(fc, fmFonts(fm_h >= 128), _alert);
          _next_refresh = _alert_expiry;   // will need refresh when alert is dismissed
        } else {
          _next_refresh = millis() + delay_millis;
        }
        _display->setColor(UIColor::primary_txt);
        _display->fmBlit(fm_buf, fm_w, fm_h);
      } else if (millis() < _alert_expiry) {  // render alert popup
        _display->setTextSize(1);
        int y = _display->height() / 3;
        int p = _display->height() / 32;
        _display->setColor(UIColor::window_bkg);
        _display->fillRect(p, y, _display->width() - p*2, y);
        _display->setColor(UIColor::primary_txt);  // draw box border
        _display->drawRect(p, y, _display->width() - p*2, y);
        _display->drawTextCentered(_display->width() / 2, y + p*3, _alert);
        _next_refresh = _alert_expiry;   // will need refresh when alert is dismissed
      } else {
        _next_refresh = millis() + delay_millis;
      }
      _display->endFrame();
    }
    if (_node_prefs->ui_auto_off_delay > 0) {
#ifdef KEEP_DISPLAY_ON_USB
    // Opt-in: refresh the auto-off deadline while externally powered, so the
    // timer counts from the moment external power is removed. Off by default
    // because OLED panels burn in quickly; only enable for LCD targets or
    // where the display is replaceable.
    if (board.isExternalPowered()) {
      _auto_off = millis() + autoOffMs();
    }
#endif
    if (millis() > _auto_off) {
      // e-ink: blank instead of the sleep symbol if set, but keep a shown message if wanted
      bool msg_shown = (curr == msg_history || curr == fav_preview);
      _display->turnOff(_node_prefs->ui_auto_off_blank && !(_node_prefs->ui_auto_off_keep_msgs && msg_shown));
    }
    }
  }

#ifdef PIN_VIBRATION
  vibration.loop();
#endif

#ifdef AUTO_SHUTDOWN_MILLIVOLTS
  if (millis() > next_batt_chck) {
    uint16_t milliVolts = getBattMilliVolts();
    // shut down only after AUTO_SHUTDOWN_LOW_READINGS low readings in a row (one every
    // 8 s), so a single reading during a TX current spike does not switch the device off
    // (idea from upstream PR #3462)
    if (milliVolts > 0 && milliVolts < AUTO_SHUTDOWN_MILLIVOLTS && !board.isExternalPowered()) {
      if (_low_batt_count < 255) _low_batt_count++;
      // never shut down while externally powered (checked above); alert shown on all displays,
      // non-eink displays keep it visible for 3s before power-off
      if (_low_batt_count >= AUTO_SHUTDOWN_LOW_READINGS) {
        if (_display != NULL) {
          _display->startFrame();
          _display->setTextSize(2);
          _display->setColor(UIColor::warning_txt);
          _display->drawTextCentered(_display->width() / 2, 20, "Low Battery.");
          _display->drawTextCentered(_display->width() / 2, 40, "Shutting Down!");
          _display->endFrame();
          if (_display->isEink() == false) { delay(3000); }
        }
        shutdown();
      }
    } else {
      _low_batt_count = 0;
    }
    next_batt_chck = millis() + 8000;
  }
#endif
}

void UITask::gotoQuickReply(const uint8_t* pub_key, const char* name, UIScreen* back) {
  _dm_return = back;
  ((QuickReplyScreen*)quick_reply)->open(pub_key, name);
  setCurrScreen(quick_reply);
}

#if UI_HAS_JOYSTICK
void UITask::gotoComposeDirect(const uint8_t* pub_key, const char* name, UIScreen* back) {
  _dm_return = back;
  ((MsgComposeScreen*)msg_compose)->resetDirect(pub_key, name);
  setCurrScreen(msg_compose);
}
#endif

bool UITask::replyTo(const uint8_t* key_prefix, const char* name, UIScreen* back) {
  ContactInfo* ci = the_mesh.lookupContactByPubKey(key_prefix, FM_KEY_PREFIX);
  if (ci == NULL) { showAlert("Contact not found", 1500); return false; }
  char shown[33];
  fmDisplayName(shown, sizeof(shown), name, ci->id.pub_key);
#if UI_HAS_JOYSTICK
  gotoComposeDirect(ci->id.pub_key, shown, back);
#else
  gotoQuickReply(ci->id.pub_key, shown, back);
#endif
  return true;
}

bool UITask::replyToChannel(uint8_t channel_idx, UIScreen* back) {
  ChannelDetails ch;
  if (!the_mesh.getChannel(channel_idx, ch)) { showAlert("Channel not found", 1500); return false; }
  char shown[33];
  fmDisplayName(shown, sizeof(shown), ch.name);
  _dm_return = back;
#if UI_HAS_JOYSTICK
  ((MsgComposeScreen*)msg_compose)->resetChannelReply(channel_idx);
  setCurrScreen(msg_compose);
#else
  ((QuickReplyScreen*)quick_reply)->openChannel(channel_idx, shown);
  setCurrScreen(quick_reply);
#endif
  return true;
}

void UITask::toggleOffGrid() {
  the_mesh.toggleOffGrid();
  notify(UIEventType::ack);
  if (the_mesh.isOffGridActive()) {
    // show the region the off-grid frequency was chosen for
    char alert[24];
    snprintf(alert, sizeof(alert), FM_T("Off-Grid on (%s)"), offGridRegionLabel(the_mesh.getNodePrefs()->freq));
    showAlert(alert, 1500);
  } else {
    showAlert("Off-Grid off", 1500);
  }
}

// ── Direct messages written on the device (2.4) ───────────────────────────
// One at a time, retried exactly like the MeshCore app (DmRetry.h).
bool UITask::startDirectMessage(const uint8_t* pub_key, const char* text) {
  if (_dm.busy() || text == NULL || text[0] == 0) return false;
  memcpy(_dm_key, pub_key, sizeof(_dm_key));
  strncpy(_dm_text, text, sizeof(_dm_text) - 1);
  _dm_text[sizeof(_dm_text) - 1] = 0;
  ContactInfo* ci = the_mesh.lookupContactByPubKey(pub_key, PUB_KEY_SIZE);
  if (ci == NULL) return false;
  _dm.timestamp = rtc_clock.getCurrentTimeUnique();   // the same for every attempt
  _dm.start(ci->out_path_len != OUT_PATH_UNKNOWN, millis());
  dmLoop();   // first attempt right away
  return true;
}

void UITask::dmLoop() {
  if (!_dm.busy()) return;
  unsigned long now = millis();
  FmDmRetry::Action a = _dm.poll(now);
  if (a == FmDmRetry::SEND || a == FmDmRetry::RESET_PATH_AND_SEND) {
    uint32_t ack = 0, timeout = 0;
    bool flood = false;
    if (the_mesh.sendDirectMessageAttempt(_dm_key, _dm.timestamp, _dm.nextAttempt(), _dm_text,
                                          a == FmDmRetry::RESET_PATH_AND_SEND, ack, timeout, flood)) {
      _dm.sent(ack, timeout, flood, the_mesh.isOffGridActive(), now);
    } else {
      _dm.sendFailed(now);
    }
    if (_display != NULL && _display->isOn()) _next_refresh = 100;   // show "sending 2/5"
  } else if (a == FmDmRetry::FAILED_NOW) {
    showAlert("Not delivered", 2500);
    refreshDisplay();
  }
}

void UITask::onACKRecv(uint32_t ack_crc) {
  if (_dm.onAck(ack_crc)) {
    notify(UIEventType::ack);
    showAlert("Delivered", 1500);
    refreshDisplay();
  }
}

const char* UITask::directMessageState(const uint8_t* pub_key, char* buf, size_t sz) const {
  if (_dm.state == FmDmRetry::IDLE || memcmp(pub_key, _dm_key, sizeof(_dm_key)) != 0) return nullptr;
  if (_dm.state == FmDmRetry::SENDING)
    snprintf(buf, sz, FM_T("sending %d/%d%s"), _dm.attempts, _dm.total, _dm.lastFlood ? FM_T(" (flood)") : "");
  else snprintf(buf, sz, "%s", _dm.state == FmDmRetry::DELIVERED ? FM_T("delivered") : FM_T("failed"));
  return buf;
}

void UITask::gotoFavList() {
  ((FavListScreen*)fav_list)->open();
  setCurrScreen(fav_list);
}

#if UI_HAS_JOYSTICK
// load channels and switch to ChannelSelectScreen.
// Implemented here (not inline in .h) because ChannelSelectScreen is not known in the header.
void UITask::gotoChannelSelect() {
  ((ChannelSelectScreen*)channel_select)->loadChannels();
  setCurrScreen(channel_select);
}
#endif

void UITask::refreshDisplay() {
  if (_display != NULL) {
    if (!_display->isOn()) {
      _display->turnOn(_node_prefs->ui_max_partial);
#ifdef DISP_BACKLIGHT
      digitalWrite(DISP_BACKLIGHT, _backlight_on ? HIGH : LOW);
#endif
    }
    _auto_off = millis() + autoOffMs();
    _next_refresh = 100;
  }
}

bool UITask::isOnRecentOrTrackingPage() const {
  if (curr == home && home != NULL) {
    HomeScreen* h = (HomeScreen*)home;
    return h->isOnRecentPage() || h->isOnTrackingPage();
  }
  return false;
}

char UITask::checkDisplayOn(char c) {
  if (_display != NULL) {
    if (!_display->isOn()) {
      _display->turnOn(_node_prefs->ui_max_partial);
#ifdef DISP_BACKLIGHT
      digitalWrite(DISP_BACKLIGHT, _backlight_on ? HIGH : LOW);
#endif
      c = 0;
    }
    _auto_off = millis() + autoOffMs();   // extend auto-off timer
    _next_refresh = 0;  // trigger refresh
  }
  return c;
}

char UITask::handleLongPress(char c) {
  // 2.4: screens re-render only every few seconds now - redraw right after a long press action
  _next_refresh = 0;
  _auto_off = millis() + autoOffMs();
  if (millis() - ui_started_at < 8000) {   // long press in first 8 seconds since startup -> CLI/rescue
    the_mesh.enterCLIRescue();
    c = 0;   // consume event
#if UI_HAS_JOYSTICK
  } else if (curr == msg_compose) {
    // long press OK on the keyboard = send (KEY_SELECT, a short press types the character)
    curr->handleInput(KEY_SELECT);
    c = 0;
#endif
#if FM_UI_SETTINGS
  } else if (curr == settings) {
    // long press in the settings screen = next value of the selected entry
    curr->handleInput(KEY_ENTER);
    c = 0;
  } else if (curr == home && ((HomeScreen*)home)->isOnSettingsPage()) {
    // long press on the Settings page = open the settings screen
    ((SettingsScreen*)settings)->resetCursor();
    setCurrScreen(settings);
    c = 0;
#endif
  } else if (curr == outdoor_menu || curr == fav_list || curr == quick_reply) {
    // Long press in menu / favourites list = execute selection
    curr->handleInput(KEY_ENTER);
    c = 0;
  } else if (curr == msg_filter) {
    // long press in MsgFilter = execute selection (M1: no joystick)
    curr->handleInput(KEY_ENTER);
    c = 0;
  } else if (curr == msg_history || curr == fav_preview) {
    // 2.4: long press on a favourite's message = reply (delete all is in the Messages menu)
    curr->handleInput(KEY_ENTER);
    c = 0;
  } else if (curr == sos_alert) {
    // Long press on SOS alarm = acknowledge
    curr->handleInput(KEY_ENTER);
    c = 0;
  } else if (curr == sos_send) {
    // long press in the SOS send screen:
    // KEY_SELECT = explicitly "long" so handleInput can distinguish short/long
    curr->handleInput(KEY_SELECT);
    c = 0;
  } else if (curr == home && ((HomeScreen*)home)->isOnFirstPage()) {
    // long press on FIRST page (message page) = open MsgFilterScreen (M1)
    setCurrScreen(msg_filter);
    _next_refresh = 0;  // refresh right away
    c = 0;
  } else if (curr == home && ((HomeScreen*)home)->isOnTrackingPage()) {
    // Long press on the Group page = open the Group menu
    ((OutdoorMenuScreen*)outdoor_menu)->resetCursor();
    setCurrScreen(outdoor_menu);
    c = 0;
  } else if (curr == home && ((HomeScreen*)home)->isOnRecentPage()) {
    // Long press on Recent page = send advert
    // advert() decides: zero hop (normal) or flood (Off-Grid)
    the_mesh.advert();
    notify(UIEventType::ack);
    showAlert("Advert sent!", 1500);
    _next_refresh = 0;  // refresh right away so the alert shows at once
    c = 0;
  } else if (curr == home && ((HomeScreen*)home)->isOnRadioPage()) {
    // 2.4: long press on the Radio page = Off-Grid on/off (was in the Group menu)
    toggleOffGrid();
    c = 0;
  } else if (curr == home && ((HomeScreen*)home)->isOnSOSPage()) {
    // long press on SOS page = open SOS send screen
    ((SOSSendScreen*)sos_send)->resetState();
    setCurrScreen(sos_send);
    c = 0;
  }
  return c;
}

#if defined(BACKLIGHT_BTN)
// FieldMesh 2.5: one action of the light button preset (SideButton.h).
// Returns the key for the current screen, 0 = none.
char UITask::runSideAction(uint8_t action) {
  switch (action) {
    case FM_SIDE_STEADY:
      _side_steady = !_side_steady;
      if (!_side_steady) {
        _backlight_off = 0;           // off now, not after ui.backlight_delay
        _side_no_peek = _side_down;   // and stay dark while the button is still held
      }
      return 0;
    case FM_SIDE_BACK:
      if (_side_woke) return 0;      // this press only switched the screen on, like the main button
      return checkDisplayOn(KEY_PREV);
    default:
      return 0;                       // FM_SIDE_LIGHT: loop() keeps the light on while held
  }
}
#endif

char UITask::handleDoubleClick(char c) {
  MESH_DEBUG_PRINTLN("UITask: double click triggered");
  checkDisplayOn(c);
  return c;
}

char UITask::handleTripleClick(char c) {
  MESH_DEBUG_PRINTLN("UITask: triple click triggered");
  checkDisplayOn(c);
  toggleBuzzer();
  c = 0;
  return c;
}

bool UITask::getGPSState() {
  if (_sensors != NULL) {
    int num = _sensors->getNumSettings();
    for (int i = 0; i < num; i++) {
      if (strcmp(_sensors->getSettingName(i), "gps") == 0) {
        return !strcmp(_sensors->getSettingValue(i), "1");
      }
    }
  } 
  return false;
}

void UITask::toggleGPS() {
    if (_sensors != NULL) {
    // toggle GPS on/off
    int num = _sensors->getNumSettings();
    for (int i = 0; i < num; i++) {
      if (strcmp(_sensors->getSettingName(i), "gps") == 0) {
        // decide by the setting - while the GPS duty cycle sleeps the board reports "0"
        if (_node_prefs->gps_enabled) {
          _sensors->setSettingValue("gps", "0");
          _node_prefs->gps_enabled = 0;
          notify(UIEventType::ack);
        } else {
          _sensors->setSettingValue("gps", "1");
          _node_prefs->gps_enabled = 1;
          notify(UIEventType::ack);
        }
        the_mesh.savePrefs();
        showAlert(_node_prefs->gps_enabled ? "GPS: Enabled" : "GPS: Disabled", 800);
        _next_refresh = 0;
        break;
      }
    }
  }
}

void UITask::toggleBuzzer() {
    // Toggle buzzer quiet mode
  #ifdef PIN_BUZZER
    if (buzzer.isQuiet()) {
      buzzer.quiet(false);
      notify(UIEventType::ack);
    } else {
      buzzer.quiet(true);
    }
    _node_prefs->buzzer_quiet = buzzer.isQuiet();
    the_mesh.savePrefs();
    showAlert(buzzer.isQuiet() ? "Buzzer: OFF" : "Buzzer: ON", 800);
    _next_refresh = 0;  // trigger refresh
  #endif
}

// trigger SOS alarm — called by UITask::onChannelMessageRecv()
void UITask::triggerSOS(const char* from, const char* text) {
  ((SOSAlertScreen*)sos_alert)->setAlert(from, text);

  // Turn on display — always, even when phone is connected
  if (_display != NULL && !_display->isOn()) {
    _display->turnOn(_node_prefs->ui_max_partial);
#ifdef DISP_BACKLIGHT
    digitalWrite(DISP_BACKLIGHT, _backlight_on ? HIGH : LOW);
#endif
  }
  _auto_off = millis() + autoOffMs();

  // Enable buzzer (overrides quiet mode — SOS is an emergency)
#ifdef PIN_BUZZER
  buzzer.quiet(false);
  _node_prefs->buzzer_quiet = 0;
  // Do NOT save prefs — buzzer_quiet stays ON after acknowledgement
  // Users who want it off can disable it manually with a triple-click
  buzzer.play("siren:d=8,o=5,b=100:d,e,d,e,d,e,d,e");
#endif

  setCurrScreen(sos_alert);
  _next_refresh = 0;
}

// buzzer helper functions for SOSAlertScreen::poll()
bool UITask::isBuzzerPlaying() {
#ifdef PIN_BUZZER
  return buzzer.isPlaying();
#else
  return false;
#endif
}

void UITask::playSOSAlarm() {
#ifdef PIN_BUZZER
  buzzer.play("siren:d=8,o=5,b=100:d,e,d,e,d,e,d,e");
#endif
}

void UITask::stopBuzzer() {
#ifdef PIN_BUZZER
  buzzer.shutdown();
#endif
}
