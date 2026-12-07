// FieldMesh repeater: menu on the device display (Station G2).
// Same class as fieldmesh-ui/UITask.cpp, only a separate file: UITask.cpp only calls fmRenderPage(),
// fmOnClick() and fmOnLongPress(). Only compiled in with -D FIELDMESH_REPEATER=1.

#include "UITask.h"
#include "target.h"
#include <Arduino.h>
#include <helpers/ui/fieldmesh/FmPages.h>   // FieldMesh 2.4 UI building kit

#ifdef FIELDMESH_REPEATER

#ifndef POWEROFF_DELAY
#define POWEROFF_DELAY 3000   // same as in UITask.cpp
#endif

// FieldMesh menu: click = next page, long press = action of the page.
// Power off only on its own page (no accidental off on the status page).
enum { FM_PAGE_STATUS = 0, FM_PAGE_OFFGRID, FM_PAGE_ROOM, FM_PAGE_ROOM_RESET, FM_PAGE_WIFI, FM_PAGE_POWER, FM_PAGE_COUNT };

// Boot screen below the meshcore logo: "FieldMesh v2.2.0", the MeshCore version with
// build date ("v1.18.0 (04 Nov 2026)", from begin()) and the node type. 21 characters fit 128 px;
// a longer test/dev name is shortened to "FM <version>".
void UITask::fmRenderBoot() {
  char line[40];
  _display->setColor(UIColor::primary_txt);
  _display->setTextSize(1);
  snprintf(line, sizeof(line), "FieldMesh %s", FIELDMESH_VERSION);
  if (_display->getTextWidth(line) > _display->width()) snprintf(line, sizeof(line), "FM %s", FIELDMESH_VERSION);
  _display->drawTextCentered(_display->width() / 2, 22, line);
  _display->drawTextCentered(_display->width() / 2, 35, _version_info);
  _display->drawTextCentered(_display->width() / 2, 48, "Repeater");
}

// 2.4: pages drawn with the shared UI building kit (src/helpers/ui/fieldmesh, same look as the
// companion OLED): header with on/off symbols, page dots, key hint, page symbols after a page change.
static uint8_t fm_rep_buf[(128 / 8) * 64];

void UITask::fmRenderPage() {
  static const FmPageTab tabs[FM_PAGE_COUNT] = { { &fmIcon16_home }, { &fmIcon16_signal }, { &fmIcon16_chat },
                                                 { &fmIcon16_trash }, { &fmIcon16_fm_wifi }, { &fmIcon16_fm_power } };
  int w = _display->width(), h = _display->height();
  if (FmCanvas::bufferSize(w, h) > (int)sizeof(fm_rep_buf)) { w = 128; h = 64; }
  FmCanvas c(fm_rep_buf, w, h);
  FmFonts f = fmFonts(false);
  bool offgrid = _fm_host && _fm_host->fmIsOffGrid();
  bool room_on = _fm_host && _fm_host->fmIsRoomOn();
  bool wifi_on = _fm_host && _fm_host->fmIsWifiOn();
  bool armed = _fm_confirm_until && millis() < _fm_confirm_until;

  char name[33], freq[16], bw[12], room[33], ssid[33];
  fmDisplayName(name, sizeof(name), _node_prefs->node_name);
  snprintf(freq, sizeof(freq), _fm_page == FM_PAGE_OFFGRID && offgrid ? "%.4f" : "%.3f", _node_prefs->freq);
  snprintf(bw, sizeof(bw), "%.2f", _node_prefs->bw);
  for (char* e = bw + strlen(bw) - 1; e > bw && (*e == '0' || *e == '.'); e--) { bool dot = *e == '.'; *e = 0; if (dot) break; }
  fmDisplayName(room, sizeof(room), _fm_host ? _fm_host->fmRoomName() : "");
  fmDisplayName(ssid, sizeof(ssid), wifi_on ? _fm_host->fmWifiSsid() : "");

  static const char* const titles[FM_PAGE_COUNT] = { nullptr, "Off-Grid", "Room server", "Room reset", "WiFi", "Power" };
  const char* hint = nullptr;
  switch (_fm_page) {
    case FM_PAGE_OFFGRID:    hint = offgrid ? "switch off" : "switch on"; break;
    case FM_PAGE_ROOM:       hint = room_on ? "switch off" : "switch on"; break;
    case FM_PAGE_ROOM_RESET: hint = armed ? "again: RESET" : "reset room"; break;
    case FM_PAGE_WIFI:       hint = wifi_on ? "switch off" : "switch on"; break;
    case FM_PAGE_POWER:      hint = "turn off"; break;
  }
  FmHint hints[1] = { { FM_KEY_HOLD, hint ? hint : "" } };
  FmStatus st;
  memset(&st, 0, sizeof(st));
  st.repeater = true; st.repWifi = wifi_on; st.repRoom = room_on; st.offgrid = offgrid;
  FmFrameSpec spec = { titles[_fm_page] ? titles[_fm_page] : name, false, tabs, FM_PAGE_COUNT, _fm_page, hints, hint ? 1 : 0, st };
  FmArea a = fmDrawFrame(c, f, spec);

  FmRepView v;
  v.freq = freq; v.bw = bw; v.sf = _node_prefs->sf; v.cr = _node_prefs->cr;
  v.offgrid = offgrid; v.region = offGridRegionLabel(_node_prefs->freq);
  v.room = room_on; v.roomName = room; v.clients = 0; v.posts = 0;
  if (room_on) _fm_host->fmRoomCounts(v.clients, v.posts);
  v.wifi = wifi_on; v.ssid = ssid; v.phones = wifi_on ? _fm_host->fmWifiStations() : 0;
  v.resetArmed = armed;
  fmDrawRepeaterPage(c, f, a, _fm_page, v);

  _fm_refresh_ms = 1000;
  unsigned long ms = millis();
  if (ms < _fm_nav_until) {   // page symbols for a moment after a page change (animated)
    float shift = 0;
    unsigned long dt = ms - _fm_anim_t0;
    if (dt < 220) {
      float t = dt / 220.0f, e = 1 - (1 - t) * (1 - t) * (1 - t);
      shift = (1 - e) * _fm_anim_dir;
      _fm_refresh_ms = 30;
    } else if ((int)(_fm_nav_until - ms) < _fm_refresh_ms) {
      _fm_refresh_ms = (int)(_fm_nav_until - ms) + 1;
    }
    fmDrawCarousel(c, tabs, FM_PAGE_COUNT, _fm_page, shift);
  }
  if (_fm_msg_until && ms < _fm_msg_until) {   // short feedback after an action
    fmDrawToast(c, f, _fm_msg);
  } else {
    _fm_msg_until = 0;
  }
  _display->setColor(UIColor::primary_txt);
  _display->fmBlit(c.data(), c.width(), c.height());
}

void UITask::fmChangePage(int dir) {
  _fm_page = (_fm_page + FM_PAGE_COUNT + dir) % FM_PAGE_COUNT;
  _fm_nav_until = millis() + 1000;
  _fm_anim_t0 = millis();
  _fm_anim_dir = (int8_t)dir;
}

void UITask::fmOnClick() {
  if (_display->isOn()) {
    fmChangePage(1);
  } else {
    _display->turnOn();
    _fm_page = FM_PAGE_STATUS;   // always wake up on the status page
  }
  _fm_msg_until = 0;
  _fm_confirm_until = 0;   // leaving the page cancels a pending reset
  _next_refresh = 0;   // redraw immediately
}

void UITask::fmOnDoubleClick() {
  if (_display->isOn()) {
    fmChangePage(-1);
  } else {
    _display->turnOn();
    _fm_page = FM_PAGE_STATUS;
  }
  _fm_msg_until = 0;
  _fm_confirm_until = 0;
  _next_refresh = 0;
}

void UITask::fmOnLongPress() {
  if (!_display->isOn()) {   // first wake the display, never act blindly
    _display->turnOn();
    _fm_page = FM_PAGE_STATUS;
    _next_refresh = 0;
    return;
  }
  switch (_fm_page) {
    case FM_PAGE_OFFGRID:
      if (_fm_host) {
        bool on = !_fm_host->fmIsOffGrid();
        _fm_host->fmSetOffGrid(on, NULL);
        strcpy(_fm_msg, on ? "Off-Grid ON" : "Off-Grid OFF");
        _fm_msg_until = millis() + 3000;
      }
      break;
    case FM_PAGE_ROOM:
      if (_fm_host) {
        bool on = !_fm_host->fmIsRoomOn();
        _fm_host->fmSetRoom(on, NULL, NULL);   // last name, or the repeater name
        strcpy(_fm_msg, on ? "Room ON" : "Room OFF");
        _fm_msg_until = millis() + 3000;
      }
      break;
    case FM_PAGE_WIFI:
      if (_fm_host) {
        bool on = !_fm_host->fmIsWifiOn();
        _fm_host->fmSetWifi(on, NULL);
        strcpy(_fm_msg, on ? (_fm_host->fmIsWifiOn() ? "WiFi ON" : "WiFi failed") : "WiFi OFF");
        _fm_msg_until = millis() + 3000;
      }
      break;
    case FM_PAGE_ROOM_RESET:
      if (_fm_host) {
        if (_fm_confirm_until && millis() < _fm_confirm_until) {
          _fm_confirm_until = 0;
          _fm_host->fmRoomReset();
          strcpy(_fm_msg, "Room reset done");
        } else {
          _fm_confirm_until = millis() + 5000;   // second long press within 5 s (page shows it inverted)
          _next_refresh = 0;
          break;
        }
        _fm_msg_until = millis() + 3000;
      }
      break;
    case FM_PAGE_POWER:
      Serial.println("Powering Off");
      _powering_off_at = millis() + POWEROFF_DELAY;
      break;
    default:
      break;   // no action on the other pages
  }
  _next_refresh = 0;   // redraw immediately
}

#endif
