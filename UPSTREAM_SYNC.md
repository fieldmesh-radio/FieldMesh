# Upstream sync guide

FieldMesh is a fork of [MeshCore](https://github.com/meshcore-dev/MeshCore). This file lists every
place where FieldMesh changes an upstream file and how to handle each of them when a new upstream
release is merged. Keep it up to date whenever a FieldMesh change touches an upstream file.

## Principle

- FieldMesh logic lives in **its own files** (never touched by upstream).
- Upstream files only get **short hooks** (one-line calls into FieldMesh code), marked with
  `FieldMesh` in a comment or wrapped in `#ifdef FIELDMESH_REPEATER`.
- Classes are split across files where needed: `MyMeshFieldMesh.cpp` implements the FieldMesh
  methods of the companion `MyMesh`, `FieldMesh*.cpp` those of the repeater `MyMesh` and `UITask`.
- The FieldMesh UI (`examples/companion_radio/ui-new/`, `ui-orig/`, `examples/simple_repeater/fieldmesh-ui/`)
  is FieldMesh's own; upstream's UIs (`src/helpers/ui/companion-new|orig|tiny`, `server`) stay pure
  upstream and are not used by FieldMesh devices (see 3.).

Quick check of all upstream touchpoints:

```
git diff <upstream-tag> HEAD --stat -- src variants examples platformio.ini
```

## Procedure

1. Wait for an upstream **release tag** (e.g. `companion-v1.19.0`). Do not merge upstream `dev`.
   Avoid cherry-picking from upstream `dev`; if a critical fix must be taken early, note it in the
   PLAN so the sync takes the upstream version of those lines.
2. Create a branch under `dev/` (the build check runs there) and merge the tag with
   `git merge --no-commit companion-vX.Y.Z`.
3. **Before resolving anything**, check for silent losses: when upstream renames or moves a folder,
   git can delete a FieldMesh file or apply its changes to an unrelated upstream file without a
   conflict (v1.19: `ui-new/UITask.cpp` was deleted, the repeater `UITask.cpp` landed in a
   Heltec variant). Restore FieldMesh files from the dev branch (`git checkout <dev-branch> -- <path>`)
   and reset upstream-only files to the tag (`git checkout companion-vX.Y.Z -- <path>`).
   Check: `git diff companion-vX.Y.Z --stat` must only list files FieldMesh changes.
4. Resolve conflicts with the rules below. Never blindly "accept both".
5. Push; **FieldMesh Build Check** must be green. Run `pio test -e native`.
6. Hardware smoke test: M1, L1, T1000-E, Station G2 (boot, Off-Grid on/off, SOS in a test
   channel, advert with GPS, app connect).
7. Merge to `main` via PR as a **merge commit, never squash** (keeps the upstream ancestry).

## Rules per file group

### 1. FieldMesh-only files - no conflicts

`examples/companion_radio/`: `MyMeshFieldMesh.cpp`, `OffGrid.h`, `GpsCycle.h`, `GpsCli.h`, `GpsPosition.h`, `TrackScheduler.h`,
`ChannelText.h`, `IdentityBackup.h`, `GpsLog.h`, `FloodPolicy.h`, `FloodLog.h`, `BlockList.h`,
`FieldMeshUiListener.h`, `FieldMeshVersion.h`, `DmRetry.h`, `QuickReplies.h`, `SideButton.h` · `src/helpers/ui/fieldmesh/` ·
`examples/simple_repeater/`: `FieldMesh*.cpp`, `FieldMesh*.h`, `web/` (dashboard page, font, contour lines, `fm_web_assets.py`) ·
`variants/station_g2/partitions_fieldmesh.csv` · `test/test_fieldmesh_*` ·
`.github/workflows/fieldmesh-*.yml` · `.github/ISSUE_TEMPLATE/` · `.github/CONTRIBUTING.md`, `.github/SECURITY.md` · `docs/FieldMesh/` (images, web flasher) · `README.md`, `RELEASE.md`,
`UPSTREAM_SYNC.md`, `THIRD_PARTY_NOTICES.md`.

`CONTRIBUTING.md` and `SECURITY.md` in the repository root are upstream's and stay unchanged; GitHub shows the files in `.github/` first, so the FieldMesh versions win.

If upstream renames or changes an API these files use, the build check shows it.

### 2. Upstream files with FieldMesh hooks - keep upstream, re-apply the hooks

If upstream restructured a function, take the upstream version and put the hook back at the
equivalent place.

**Companion (`examples/companion_radio/`)**

| File | FieldMesh change |
|---|---|
| `MyMesh.h` | includes `GpsCycle.h`, `TrackScheduler.h`, `FieldMeshVersion.h`, `FieldMeshUiListener.h`; `AdvertPath`: `has_gps`, `gps_timestamp`; one FieldMesh block at the end of the class (members incl. `_fm_ui`, `getCADFailMaxDuration()` and `onAdvertRecv()` overrides, public API incl. `advert()`, `getRecentlyHeard()`, `setFieldMeshUi()` - upstream removed `advert()`/`getRecentlyHeard()` in v1.19, FieldMesh keeps them in `MyMeshFieldMesh.cpp`) |
| `MyMesh.cpp` | `_app_initialized` guard in `logRxRaw`, `onContactPathUpdated`, `queueMessage`, `onChannelMessageRecv`, `checkSerialInterface`, set in `CMD_APP_START` · `fmNoteAdvertGps()` in `onDiscoveredContact` · `sendFloodScoped`: un-scoped while repeat is on (#25) · `getRetransmitDelay`: `fmRelayDelay()` while Off-Grid · `calcFloodTimeoutMillisFor`: `+ fmFloodTimeoutExtra()` · `fmBegin()` in `begin()` · `repeat_freq_ranges[]` (`#else` branch: FieldMesh ranges, **never replace with upstream values**) · `fmOnAppRadioParams()` + `fmOnNetworkChange()` in `CMD_SET_RADIO_PARAMS` · `fmFilterRelay()` in `filterRecvFloodPacket` (Off-Grid) · `fmUpdateAutoAdvertTimer()` in `CMD_SET_OTHER_PARAMS` · `reportSetting()` in the sensor settings list · `fmLoop()` at the end of `loop()` · `fmGpsCommandKind()` before the GPS CLI (`GpsCli.h`: GpsCycle owns the GPS; `gps once` via `fmGpsOnce()`, period/first-fix settings refused) · `fmAppVersion(FIRMWARE_VERSION)` instead of `FIRMWARE_VERSION` in `CMD_DEVICE_QUERY` and the CLI `ver` · block list: `fmBlockDirectMsg()` in `CMD_SEND_TXT_MSG`, `fmBlockChannelCmd()` in `CMD_SEND_CHANNEL_TXT_MSG`, `fmBlockLogin()` in `CMD_SEND_LOGIN` |
| `src/helpers/CompanionNodePrefs.h` (was `examples/companion_radio/NodePrefs.h` until v1.18) | include of `BlockList.h` (relative path); `normal_freq/bw/sf/cr`, `blocklist`, `quick_reply_lang`, `side_btn_preset`, `side_btn_hold_ms`, `key_tone`, `msg_tone`; JSON object `"fm"` (`FieldMeshPrefs`) after upstream's `"ui"` - FieldMesh prefs never go into upstream objects |
| `DataStore.cpp` | `IdentityBackup` hooks (begin, identity saved, prefs saved); binary migration reads the FieldMesh fields at the end of old pref files |
| `main.cpp` | static BLE PIN (no random PIN on display devices); `FM_GPS_LOG` diagnostic build. `ui_task` is created in each variant's `target.cpp` since v1.19 |

**Repeater (`examples/simple_repeater/`)** - everything inside `#ifdef FIELDMESH_REPEATER`

| File | FieldMesh change |
|---|---|
| `MyMesh.h` | include `FieldMeshRepeater.h`; base class `FieldMeshUIHost`; member block after `matching_peer_indexes`; overrides `onAckRecv`, `searchChannelsByHash`, `onGroupDataRecv`, `getCADFailMaxDuration`, `filterRecvFloodPacket` (if upstream adds its own `filterRecvFloodPacket` to the repeater, merge both); `FieldMeshUIHost` implementation; `getFirmwareVer()` returns `fmAppVersion(FIRMWARE_VERSION)` |
| `MyMesh.cpp` | `fmStatsRx/Tx` in `logRx/logTx` · `fmOffGridRegion` + `fmRoomRecv` in `onRecvPacket` · `fmOffGridIgnoresHopPolicy` in `allowPacketForward` · Off-Grid un-scoped send at the top of `sendFloodScoped` · `fmNodeSeen` in `onAnonDataRecv`, `onPeerDataRecv` · `fmNodeHeard` in `onAdvertRecv` · `fmInitMembers()` in the constructor · `fmBegin()` in `begin()` · `fmRoomSendAdvert` after the adverts · `fmHandleCommand` in `handleCommand` · `fmRelayDelay()` in `getRetransmitDelay` · advert + `fmOnNetworkChange()` after Off-Grid radio switch · `fmRoomLoop/fmStatsLoop/fmWebLoop` in `loop()` · `fmWebIsOn()` in `hasPendingWork()` · `getFirmwareVer()` instead of `FIRMWARE_VERSION` in `REQ_TYPE_GET_OWNER_INFO` |
| `main.cpp` | `ui_task.setFieldMeshHost()` after upstream's `ui_task.begin()` |

**Shared code (`src/`)**

| File | FieldMesh change |
|---|---|
| `helpers/BaseChatMesh.h/.cpp` | `lastAdvertHasLatLon()` (GPS flag of the advert being processed; replaces the old bit-4 hack in `contact.type`) |
| `helpers/sensors/LocationProvider.h`, `MicroNMEALocationProvider.h` | NMEA sentence callback (GSV signal levels for `GpsCycle`). Not in `RakLocationProvider` (RAK4631, untested) |
| `helpers/ui/DisplayDriver.h`, `GxEPDDisplay.h/.cpp` | 2.4 UI: `fmNativeWidth()` / `fmNativeHeight()` / `fmBlit()` (whole 1-bit frame in panel pixels; default = `drawXbm`, GxEPD draws 200x200 unscaled). Keep the three virtuals when taking the upstream version. |
| `helpers/ui/SH1106Display.cpp` | `SH1106_COLUMN_OFFSET` in `begin()` (helper `FmSh1106Offset` above it): sets the RAM column offset of `Adafruit_SH1106G`, only where a variant defines it (FieldMesh G2 repeater: `0`). |

**Variants**

| File | FieldMesh change |
|---|---|
| `variants/station_g2/platformio.ini` | env `Station_G2_fieldmesh_repeater` (all three repeater envs: `-I examples/simple_repeater/fieldmesh-ui`; `extra_scripts` = `${esp32_base.extra_scripts}` + `pre:examples/simple_repeater/web/fm_web_assets.py`; if upstream changes `extra_scripts` of `esp32_base`, nothing to do) |
| `variants/station_g3_esp32/platformio.ini` | env `Station_G3_ESP32_fieldmesh_repeater` (uses `variants/station_g2/partitions_fieldmesh.csv`) |
| `variants/heltec_v4/platformio.ini` | env `heltec_v4_fieldmesh_repeater` |
| `variants/wio-tracker-l1/target.*`, `wio-tracker-l1-1w/target.*` | `joystick_up`, `joystick_down` buttons |
| `variants/thinknode_m1/platformio.ini`, `wio-tracker-l1/platformio.ini`, `lilygo_techo/platformio.ini`, `t1000-e/platformio.ini`, `meshtracker_x1/platformio.ini` | companion envs of tested devices use the FieldMesh UI: `-I examples/companion_radio/ui-new` (or `ui-orig`) and `+<../examples/companion_radio/ui-new/*.cpp>` instead of upstream's `companion-new|orig` (marked `FieldMesh: own UI`). A newly tested device gets the same two lines. |
| `variants/thinknode_m1/variant.h` | `LED_STATE_ON` is `HIGH`. Upstream fixed the same after v1.19.0 (PR #2105, with new LED pin names): take the upstream version of the whole file |

**Other:** `license.txt` (FieldMesh copyright line).

### 3. FieldMesh's own UIs - keep FieldMesh, review the upstream diff

`examples/companion_radio/ui-new/` (`UITask.*`, `icons.h`), `examples/companion_radio/ui-orig/`
(`UITask.*`, `Button.*`), `examples/simple_repeater/fieldmesh-ui/` (`UITask.*`, only compiled with
`FIELDMESH_REPEATER`; the stock repeater envs build `examples/simple_repeater` recursively next to
upstream's `src/helpers/ui/server`).

Since v1.19 upstream keeps its UIs in `src/helpers/ui/companion-new|orig|tiny` and `server`. Those
folders stay **pure upstream** (always take the tag's version) and FieldMesh devices do not compile
them. The FieldMesh UIs follow the upstream interface: constructor `(board, display)` (created in the
variant's `target.cpp`), the upstream `begin()` signature, `AbstractUITask` / `MeshEventListener` from
`src/helpers`. FieldMesh-only UI events go through `FieldMeshUiListener.h`.

On a sync:
1. Keep the FieldMesh version (restore it if git deleted it, see Procedure step 3).
2. Review what upstream changed in its UIs: `git diff <old-tag> <new-tag> -- src/helpers/ui/companion-new src/helpers/ui/companion-orig src/helpers/ui/server`.
3. Port what FieldMesh wants (bug fixes, new display/driver APIs, settings the CLI changes) as
   separate commits.
4. Settings the upstream UIs read (e.g. the `ui.*` prefs of the companion CLI) are honoured by
   the FieldMesh UI too, unless they contradict a FieldMesh decision (v1.19: `ui.show_clock` - no
   clock in FieldMesh; `ui.gps_action` - GpsCycle owns the GPS).
5. If upstream changed the UI interface (`AbstractUITask`, `MeshEventListener`, `begin()`, prefs),
   the build check shows it.

### 4. Take upstream once it has the same fix

Nothing open (v1.19 brought the e-ink power-off rework and the M1 `PIN_BUTTON2` fix; FieldMesh's
own versions are gone).

## Watch list

- `FieldMeshRoom.cpp` is a copy of the room server's login/post/request handling: on every sync,
  check `examples/simple_room_server/MyMesh.cpp` and `ClientACL` for security fixes and port them
  (v1.19: `last_req_timestamp`, UTF-8 check, `putClient()` may return NULL).
- Upstream's GPS (`CommonGpsPrefs`, periodic acquisition, `GpsGuard`) - GpsCycle owns the GPS on
  the companion; new GPS CLI commands that switch the GPS go into `GpsCli.h`.
