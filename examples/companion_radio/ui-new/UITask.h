#pragma once

struct AdvertPath;  // forward declaration for countOnlineNodesExcluding

#include <MeshCore.h>
#include <helpers/ui/DisplayDriver.h>
#include <helpers/ui/UIScreen.h>
#include <helpers/SensorManager.h>
#include <helpers/MultiSerialInterface.h>
#include <Arduino.h>
#include <helpers/sensors/LPPDataHelpers.h>

#ifndef LED_STATE_ON
  #define LED_STATE_ON 1
#endif

#ifdef PIN_BUZZER
  #include <helpers/ui/buzzer.h>
#endif
#ifdef PIN_VIBRATION
  #include <helpers/ui/GenericVibration.h>
#endif

#include <helpers/BaseChatMesh.h>
#include <helpers/ui/AbstractUITask.h>
#include <helpers/CompanionNodePrefs.h>
#include "../FieldMeshUiListener.h"   // FieldMesh: onClockAdjusted

// upstream repeater discovery screen
#ifdef UI_NO_DISCOVER_SCREEN
  #error "UI_NO_DISCOVER_SCREEN is obsolete - use -D UI_DISCOVER_SCREEN=0 instead"
#endif

#ifndef UI_DISCOVER_SCREEN
  #define UI_DISCOVER_SCREEN  1
#endif

#if UI_DISCOVER_SCREEN
  #ifdef UI_RECENT_LIST_SIZE
    #define DISCOVERED_NODES_TABLE_SIZE UI_RECENT_LIST_SIZE
  #else
    #define DISCOVERED_NODES_TABLE_SIZE 4
  #endif

struct DiscoveredNode {
  float snr_in;
  float snr_out;
  uint8_t pubkey_prefix[9];
  uint8_t type;
  char name[32];
};
#endif

#include "../DmRetry.h"   // FieldMesh 2.4: direct messages written on the device

// FieldMesh 2.5: settings page on the device. For now it only holds the light button settings,
// so it exists only on boards with a light button (BACKLIGHT_BTN: ThinkNode M1, T-Echo).
#if defined(BACKLIGHT_BTN)
  #define FM_UI_SETTINGS 1
#else
  #define FM_UI_SETTINGS 0
#endif

class UITask : public AbstractUITask, public FieldMeshUiListener {
  // ── Private Member ─────────────────────────────────────────────────────────
  DisplayDriver* _display;
  SensorManager* _sensors;
#ifdef PIN_BUZZER
  genericBuzzer buzzer;
  uint8_t _buzzer_quiet_pref = 0;   // last applied prefs.buzzer_quiet (CLI "set buzzer")
#endif
#ifdef PIN_VIBRATION
  GenericVibration vibration;
#endif
  unsigned long _next_refresh, _auto_off;
  NodePrefs* _node_prefs;
  char _alert[80];
  unsigned long _alert_expiry;
  char _alert_next[32];          // shown right after the current alert expires
  int _alert_next_ms;
  int _msgcount;
  int _num_unread;               // internal unread counter (independent of _msgcount)
  char _latest_fav_name[33];     // name of the most recent favourite with a message
  uint32_t _latest_fav_time;     // timestamp of its last message

  // Online node cache — nodes heard (advert or message) within the last 30 minutes
  struct OnlineNode {
    char     name[33];
    uint32_t last_seen;
  };
  static const int ONLINE_CACHE_SIZE = 16;
  OnlineNode _online_nodes[ONLINE_CACHE_SIZE];
  unsigned long ui_started_at, next_batt_chck;
  uint8_t _low_batt_count;   // consecutive readings below AUTO_SHUTDOWN_MILLIVOLTS
  unsigned long next_backlight_btn_check = 0;
  unsigned long _backlight_off = 0;     // backlight button devices: light on until (ui.backlight_delay)
#if defined(BACKLIGHT_BTN)
  // light button presets (SideButton.h)
  bool _side_down = false;              // button held (as last seen by loop())
  bool _side_woke = false;              // this press switched the screen on: no navigation for it
  bool _side_hold_done = false;         // long press action already ran for this press
  bool _side_no_peek = false;           // steady light switched off during this press: stay dark
  bool _side_steady = false;            // steady light on (not saved)
  unsigned long _side_down_at = 0;
  char runSideAction(uint8_t action);
#endif
#if UI_HAS_JOYSTICK
  bool _buttons_locked = false;         // L1: joystick locked with Back double click (upstream v1.19)
  unsigned long _unlock_until = 0;      // a joystick press before this unlocks
  int  handleLocked(int ev, char key);
  void lockButtons(bool lock);
#endif
#ifdef DISP_BACKLIGHT
  bool _backlight_on = false;           // current backlight state
  bool _backlight_initialized = false;  // set to true only after boot
  #ifdef PIN_BUTTON2
  bool _btn2_was_pressed = false;       // debounce flag of the toggle button
  #endif
#endif
#ifdef PIN_STATUS_LED
  int led_state = 0;
  int next_led_change = 0;
  int last_led_increment = 0;
#endif

#ifdef PIN_USER_BTN_ANA
  unsigned long _analogue_pin_read_millis = millis();
#endif

  // screen instances
  UIScreen* splash;
  UIScreen* home;
  UIScreen* msg_history;    // message history (one message per view)
  UIScreen* msg_filter;     // filter/navigation screen
  UIScreen* fav_preview;    // favourite popup (most recent message from a favourite)
  UIScreen* outdoor_menu;   // Group menu (all favourites, GPS share, Off-Grid)
  UIScreen* fav_list;       // favourites list and contact details (2.4)
  UIScreen* quick_reply;    // quick replies for a direct message (one-button boards, 2.4)

  // direct message written on the device: one at a time, retried like the app (DmRetry.h)
  FmDmRetry _dm;
  uint8_t _dm_key[32];
  char _dm_text[72];
  UIScreen* _dm_return = nullptr;   // screen to go back to after writing
  void dmLoop();
  UIScreen* sos_alert;      // SOS alarm screen (received)
  UIScreen* sos_send;       // SOS send screen
#if FM_UI_SETTINGS
  UIScreen* settings;       // settings menu (2.5)
#endif
#if UI_HAS_JOYSTICK
  UIScreen* channel_select; // channel selection (L1 only)
  UIScreen* msg_compose;    // keyboard screen (L1 only)
#endif
  UIScreen* curr;

  void userLedHandler();

  // Button action handlers
  char checkDisplayOn(char c);
  char handleLongPress(char c);
  char handleDoubleClick(char c);
  char handleTripleClick(char c);

public:
  // ── Public Interface ───────────────────────────────────────────────────────

  UITask(mesh::MainBoard* board, DisplayDriver* display = NULL) : AbstractUITask(board), _display(display), _sensors(NULL) {
    next_batt_chck = _next_refresh = 0;
    _low_batt_count = 0;
    _msgcount = 0;
    ui_started_at = 0;
    curr = NULL;
    _num_unread = 0;
    _latest_fav_name[0] = 0;
    _latest_fav_time = 0;
    memset(_online_nodes, 0, sizeof(_online_nodes));
    memset(_dm_key, 0, sizeof(_dm_key));
    _dm_text[0] = 0;
  }

  // same signature as the upstream UITasks (main.cpp); mesh, ver and build_date are not needed here
  void begin(DisplayDriver* display, SensorManager* sensors, NodePrefs* node_prefs, MultiSerialInterface* serial,
             BaseChatMesh* mesh, uint32_t ble_pin, const char* ver, const char* build_date);

  // setCurrScreen public — screen classes can navigate directly
  void setCurrScreen(UIScreen* c);

  // Navigation helpers
  void gotoHomeScreen()    { setCurrScreen(home); }
  void gotoMsgFilter()     { setCurrScreen(msg_filter); }  // used by MsgComposeScreen::_doSend()
  void gotoGroupMenu()     { setCurrScreen(outdoor_menu); }
  void gotoFavList();      // impl. in .cpp (FavListScreen is not known in the header)
  // write a direct message (quick replies / keyboard), then go back to 'back' (nullptr = home)
  void gotoQuickReply(const uint8_t* pub_key, const char* name, UIScreen* back);
#if UI_HAS_JOYSTICK
  void gotoComposeDirect(const uint8_t* pub_key, const char* name, UIScreen* back);
#endif
  void returnFromDirect()  { setCurrScreen(_dm_return ? _dm_return : home); }
  // reply to a favourite: opens quick replies (one button) or the keyboard (joystick)
  bool replyTo(const uint8_t* key_prefix, const char* name, UIScreen* back);
  bool replyToChannel(uint8_t channel_idx, UIScreen* back);   // answer in the channel of the message
  void toggleOffGrid();   // 2.4: Radio page, long press

  // direct messages (2.4): start sending (false while another one is still being sent)
  bool startDirectMessage(const uint8_t* pub_key, const char* text);
  // state text for this contact ("sending 2/5 (flood)", "delivered", "failed"), nullptr if none
  const char* directMessageState(const uint8_t* pub_key, char* buf, size_t sz) const;
#if UI_HAS_JOYSTICK
  void gotoChannelSelect();  // loads channels and switches to channel_select (impl. in .cpp)
#endif

  void showAlert(const char* text, int duration_millis);
  void showAlertNext(const char* text, int duration_millis);   // queued after the current alert

  // Getter
  int         getMsgCount()  const { return _msgcount; }
  int         getNumUnread() const { return _num_unread; }
  const char* getLatestFavoriteName() const { return _latest_fav_name; }
  uint32_t    getLatestFavoriteTime() const { return _latest_fav_time; }

  // Online node cache
  void updateOnlineNode(const char* name, uint32_t timestamp);
  int  countOnlineNodes(uint32_t now, uint32_t window_secs = 1800) const;
  // Like countOnlineNodes but skips entries whose name already appears in a
  // fresh advert (adv_buf[0..adv_count-1] with recv_timestamp within window).
  // Use this to avoid double-counting nodes that both advertised and sent a message.
  int  countOnlineNodesExcluding(uint32_t now, uint32_t window_secs,
                                  const AdvertPath* adv_buf, int adv_count) const;

  bool hasDisplay() const { return _display != NULL; }
  bool isButtonPressed() const;

  // MsgHistoryScreen keeps _num_unread in sync
  void decrementUnread()        { if (_num_unread > 0) _num_unread--; }
  void resetUnread()            { _num_unread = 0; }
  void setUnreadCount(int n)    { _num_unread = (n >= 0) ? n : 0; }  // set directly
  void clearFavoriteCache()     { _latest_fav_name[0] = 0; _latest_fav_time = 0; }

  // display auto-off delay from the prefs ("set ui.auto_off_delay"), 0 = never
  uint32_t autoOffMs() const { return (uint32_t)_node_prefs->ui_auto_off_delay * 1000UL; }
  bool areButtonsLocked() const {
#if UI_HAS_JOYSTICK
    return _buttons_locked;
#else
    return false;
#endif
  }

  bool isBuzzerQuiet() {
#ifdef PIN_BUZZER
    return buzzer.isQuiet();
#else
    return true;
#endif
  }

  void toggleBuzzer();
  bool getGPSState();
  void toggleGPS();

  void triggerSOS(const char* from, const char* text);
  bool isBuzzerPlaying();
  void playSOSAlarm();
  void stopBuzzer();

  // MeshEventListener
  void onMessageRecv(mesh::Packet *pkt, const ContactInfo &from, uint8_t txt_type, uint32_t sender_timestamp, const char* text) override;
  void onChannelMessageRecv(mesh::Packet *pkt, ChannelDetails& channel_details, const char* text) override;
  void onQueueSizeChanged(int msgcount) override;
  void onDiscoveredContact(ContactInfo &contact, bool is_new, uint8_t path_len, const uint8_t* path) override;
  void onControlDataRecv(const mesh::Packet* pkt) override;
  void onClockAdjusted(int32_t delta_secs) override;   // FieldMeshUiListener
  void onACKRecv(uint32_t ack_crc) override;

  // FieldMesh message handling (called from the listener methods above)
  void msgRead(int msgcount);
  void newMsg(uint8_t path_len, const char* from_name, const char* text, int msgcount, bool is_favorite = false, const char* channel_name = nullptr,
              const uint8_t* sender_key = nullptr);

  // from AbstractUITask
  void notify(UIEventType t = UIEventType::none) override;
  void loop() override;

  void shutdown(bool restart = false);
  void refreshDisplay();
  bool isOnRecentOrTrackingPage() const;
};
