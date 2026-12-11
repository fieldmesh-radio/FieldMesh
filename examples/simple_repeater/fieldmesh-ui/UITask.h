#pragma once

// FieldMesh repeater UI (menu on the Station G2 and other repeaters with a display).
// Only used by the *_fieldmesh_repeater envs (-I examples/simple_repeater/fieldmesh-ui);
// the stock repeater envs use upstream's src/helpers/ui/server/UITask.
#ifdef FIELDMESH_REPEATER

#include <helpers/ui/DisplayDriver.h>
#include <helpers/CommonCLI.h>
#include "../FieldMeshRepeater.h"   // FieldMesh menu (only active with FIELDMESH_REPEATER)

class UITask {
  mesh::MainBoard* _board;
  DisplayDriver* _display;
  unsigned long _next_read, _next_refresh, _auto_off;
  int _prevBtnState;
  NodePrefs* _node_prefs;
  char _version_info[32];
  unsigned long _powering_off_at = 0;
  unsigned long _started_at = 0;

  void renderCurrScreen();
#ifdef FIELDMESH_REPEATER
  FieldMeshUIHost* _fm_host = NULL;
  uint8_t _fm_page = 0;
  char _fm_msg[24];
  unsigned long _fm_msg_until = 0;
  unsigned long _fm_confirm_until = 0;   // second long press confirms a reset
  unsigned long _fm_nav_until = 0, _fm_anim_t0 = 0;   // 2.4: page symbols after a page change
  int8_t _fm_anim_dir = 0;
  int _fm_refresh_ms = 1000;

  void fmRenderBoot();   // boot screen text below the logo
  void fmRenderPage();
  void fmOnClick();
  void fmOnDoubleClick();   // 2.4: previous page
  void fmChangePage(int dir);
  void fmOnLongPress();
#endif
public:
  UITask(mesh::MainBoard* board, DisplayDriver* display) : _board(board), _display(display) { _next_read = _next_refresh = 0; }
  // role_lbl: upstream boot screen text; the FieldMesh boot screen shows its own (fmRenderBoot)
  void begin(NodePrefs* node_prefs, const char* build_date, const char* firmware_version, const char* role_lbl);
#ifdef FIELDMESH_REPEATER
  void setFieldMeshHost(FieldMeshUIHost* host) { _fm_host = host; }
#endif

  void loop();
};

#endif // FIELDMESH_REPEATER
