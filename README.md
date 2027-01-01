<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/FieldMesh/brand/logo-dark.svg">
    <img src="docs/FieldMesh/brand/logo-light.svg" alt="FieldMesh" width="440">
  </picture>
</p>

<p align="center"><b>A MeshCore firmware fork optimized for outdoor use — festivals, hiking, off-grid events, and situations where you need your radio network to do more than stock MeshCore offers.</b></p>

<p align="center"><img src="docs/FieldMesh/images/hero_m1_l1.jpg" width="100%" alt="ThinkNode M1 and Wio Tracker L1 running FieldMesh"></p>

<p align="center">
  <a href="https://fieldmesh-radio.github.io/FieldMesh/"><img src="https://img.shields.io/badge/WEB%20FLASHER-INSTALL-F2B544?style=for-the-badge&labelColor=0F1412" alt="Web Flasher: install"></a>
  <a href="../../releases/latest"><img src="https://img.shields.io/github/v/release/fieldmesh-radio/FieldMesh?style=for-the-badge&label=RELEASE&color=F2B544&labelColor=0F1412" alt="Latest release"></a>
  <a href="https://github.com/meshcore-dev/MeshCore"><img src="https://img.shields.io/badge/MESHCORE-v1.19.0-F2B544?style=for-the-badge&labelColor=0F1412" alt="Based on MeshCore v1.19.0"></a>
</p>

**Contents:** [New in 2.4](#new-in-24) · [Why FieldMesh?](#why-fieldmesh) · [Supported devices](#supported-devices) · [Install & update](#install--update) · [Using your device](#using-your-device) · [Features](#features) · [FieldMesh Repeater](#fieldmesh-repeater-station-g2-heltec-v4) · [Building](#building-from-source) · [Limitations](#limitations--known-issues) · [FAQ](#faq)

## New in 2.4

- **A new interface on the ThinkNode M1, Wio Tracker L1 and T-Echo** — icons in a sidebar (M1) or along the bottom (L1), bigger numbers, and a hint at the bottom of every screen telling you what the buttons do
- **Group page** — all your favourites with distance, last heard and hops, and a detail page for each one
- **Answer from the device** — reply to a favourite or write to them directly: with the keyboard on the L1, with quick replies on the M1. Direct messages are retried until delivered, like in the app
- **SOS alarm** — shows who sent it, how far away they are and their battery level
- **Based on MeshCore 1.19** — screen auto-off and backlight settings, key lock on the L1, hop counts and more
- **Station G2 menu** in the same new style

Older changes: [RELEASE.md](RELEASE.md).

## Why FieldMesh?

MeshCore is a great platform, but some things that matter in the field require manual workarounds or aren't there at all. FieldMesh adds:

- **Battery-friendly GPS tracking** — the GPS sleeps between fixes; your node sends its position when you move, plus a heartbeat every 10 minutes, to nodes in direct range only — no extra network load
- **A group page** — your favourites with distance, last heard and hops at a glance
- **Off-Grid mode** — one press switches your group to its own frequency (picked automatically for your region) where every node relays
- **SOS** — send and receive emergency alerts with a buzzer alarm, even if your phone isn't connected
- **Messages without a phone** — read messages on the device and answer your favourites: with a keyboard on the Wio Tracker L1, with quick replies on the ThinkNode M1
- **FieldMesh Repeater** — turns a Station G2 or Heltec V4 into a base station for your camp: repeater, message board, SOS display, weather, sun times and a WiFi dashboard for phones

The goal is a node you can put in your backpack, forget about, and trust that it's doing its job. More about the motivation in my [blog post](https://www.tobiasguertler.de/blog/en/fieldmesh).

## Supported devices

| Device | What it is | Release file |
|---|---|---|
| **Elecrow ThinkNode M1** | Tracker with E-Ink display, GPS switch, one button, buzzer | `ThinkNode_M1_companion_radio_ble_FieldMesh…zip` |
| **Seeed Wio Tracker L1 / L1 Pro** | Tracker with OLED display and joystick (can write messages); the L1 Pro is the same board with case and battery | `WioTrackerL1_companion_radio_ble_FieldMesh…zip` |
| **LilyGo T-Echo** | Tracker with E-Ink display and GPS; buttons like the ThinkNode M1 | `LilyGo_T-Echo_companion_radio_ble_FieldMesh…zip` |
| **Seeed T1000-E** | Card-sized tracker without display, one button, buzzer | `t1000e_companion_radio_ble_FieldMesh…zip` |
| **SenseCAP MeshTracker X1** | Tracker without display, one button, buzzer, RGB LED and vibration | `MeshTracker_X1_companion_radio_ble_FieldMesh…zip` |
| **Station G2** | FieldMesh Repeater — base station for a camp or a tour | `Station_G2_fieldmesh_repeater_FieldMesh…_full.bin` |
| **Heltec V4** | FieldMesh Repeater on a small board, with or without OLED | `heltec_v4_fieldmesh_repeater_FieldMesh…_full.bin` |

The trackers are normal MeshCore companions: pair them with the MeshCore app as usual. All FieldMesh features also work without the phone. The T-Echo, the X1 and the Heltec V4 were tested by the community.

Other devices can be [built from source](#building-from-source) but are not tested on hardware and have no prebuilt firmware.

## Install & update

### Web flasher (recommended)

1. Open the **[FieldMesh Web Flasher](https://fieldmesh-radio.github.io/FieldMesh/)** in **Chrome or Edge on a computer** (Windows, macOS, Linux). Phones and Safari do not work.
2. Connect the device with a USB **data** cable and pick it in the list.
3. Follow the two or three steps on the page:
   - **Trackers:** *Start update mode*, then *Flash* (pick the port again — its name may change).
   - **Repeaters:** *Flash*. If the board is not found, put it into download mode and click *Flash* again — Station G2: hold the download button, press reset briefly, release; Heltec V4: the same with PRG and RST.

The flasher installs the current release, for the first installation and for every update. It never erases the device.

> [!IMPORTANT]
> **Back up your private key first** if you come from a **stock MeshCore repeater** on the Station G2 or from **FieldMesh 1.x** (formerly V5.x). In both cases the device's identity (public key) and settings can be lost:
> - **Station G2:** the FieldMesh Repeater uses a larger app partition. Run `get prv.key` on the USB serial console and keep the output; restore with `set prv.key …`.
> - **Trackers on FieldMesh 1.x:** export the private key in the MeshCore app.
>
> Updates within FieldMesh 2.x keep settings, contacts and identity; the trackers also keep their own [backup](#identity-backup). Exporting the private key before a first install is a good habit anyway.

### Manual install

Download the file for your device from the [latest release](../../releases/latest) (see [Supported devices](#supported-devices)).

- **Trackers:** flash the `.zip` with the [MeshCore Flasher](https://flasher.meshcore.io) as custom firmware.
- **Repeaters:** write the `…_full.bin` at address **0x0** with a web ESP flasher — [esptool-js](https://espressif.github.io/esptool-js/) or, if that is down, the [Adafruit WebSerial ESPTool](https://adafruit.github.io/Adafruit_WebSerial_ESPTool/) (offset `0`). Do **not** use *Erase*. Download mode: hold the download button, press reset briefly, release.

### Updating the repeater

- **From the dashboard** (once the box is running): *Setup* → log in → *Firmware update*, upload the `…_update.bin`. Settings, room, team and identity stay. The box restarts by itself.
- **Via USB:** the FieldMesh Web Flasher or a web ESP flasher (full image at 0x0, as above). This always works.

<details>
<summary><strong>Why not the update file or the MeshCore Flasher over USB?</strong></summary>

The ESP32 has two app slots. An update from the dashboard is written to the slot that is not running and the box then starts from there. Flashers that write the update file to 0x10000 (like the MeshCore Flasher) always write slot 1 — if the box currently runs from slot 2, that update is ignored. The full image also resets the start slot to slot 1.

</details>

## Using your device

<p align="center">
  <img src="docs/FieldMesh/images/ui_l1_messaging.jpg" width="49%" alt="Wio Tracker L1: writing a channel message without a phone">
  <img src="docs/FieldMesh/images/ui_m1_group_tracking.jpg" width="49%" alt="ThinkNode M1: group page with distance and hops">
</p>
<p align="center">
  <img src="docs/FieldMesh/images/ui_m1_offgrid.jpg" width="49%" alt="ThinkNode M1: radio page in Off-Grid mode">
  <img src="docs/FieldMesh/images/ui_m1_sos_alarm.jpg" width="49%" alt="ThinkNode M1: incoming SOS alarm">
</p>

All screens of the ThinkNode M1, Wio Tracker L1 and the repeater: [screens](docs/FieldMesh/screens/)

### ThinkNode M1, LilyGo T-Echo and Wio Tracker L1 (display)

The T-Echo works like the ThinkNode M1. The bottom line of every screen shows what the buttons do right now.

| | ThinkNode M1 / T-Echo (one button) | Wio Tracker L1 (joystick) |
|---|---|---|
| Next / previous page | Press / 2× press | Joystick right / left |
| Page action | Hold | OK for harmless actions (messages, GPS, search), hold for anything others notice (advert, Group menu, Off-Grid, SOS) |
| Menus and lists | Press = next, hold = select, 2× = back | Up / down, OK, Back button |
| Buzzer on/off | 3× press | 3× Back button |
| Key lock | — | 2× Back button; to unlock 2× Back, then press the joystick |

| Page | What you see | Action |
|---|---|---|
| Start | New messages, nodes online (last 30 min), the latest favourite, GPS share and Off-Grid | Messages menu |
| Heard | All nodes heard recently, newest first; a filled dot = heard in the last 30 min | Send an advert now |
| Group | Your favourites, nearest first, with distance, last heard and hops | Menu: *All favourites* (detail page, write), *GPS share* on/off |
| Radio | Frequency, mode, BW / SF / CR, TX power, noise floor; relay counters in Off-Grid | Off-Grid on/off |
| GPS | Fix, position, satellites, altitude | GPS on/off |
| Repeaters | Repeaters in direct range with the signal in both directions | Search |
| Settings (M1, T-Echo) | Light button preset, long press time, light time; M1 also key tone and message tone | Open the settings |
| SOS | | Send an SOS (two confirmations) |

Devices with sensors also have a Sensors page. On an SOS alarm, hold (M1) or OK (L1) acknowledges it. A long press within the first 8 seconds after power-on starts the CLI rescue mode (upstream).

**Light button** (ThinkNode M1, T-Echo): press = screen and light on, 2× = full E-Ink refresh (clears ghosting), 3× = screen off.

The Settings page chooses what a press and a long press of the light button do. 2× and 3× stay the same in every preset, and any press switches the screen on.

| Preset | Press | Long press |
|---|---|---|
| Light (default) | Light | Light |
| Light/Lock | Light | Light stays on / off |
| Back/Lock | Back (as 2× on the main button) | Light stays on / off |
| Lock | Light stays on / off | Light stays on / off |

"Light" keeps the light on while the button is held and then for the light time (0 s = off when released). A light switched on with "Lock" stays on until the next such press or 3×, and is off again after a restart. The long press time (0.5 to 1.5 s, default 1 s) only matters for the presets with "Lock".

On the M1 the Settings page also switches the key tone (key actions and the start-up tune) and the message tone on and off. Triple click on the main button still turns the whole buzzer off. The SOS alarm always sounds, whatever these settings are.

<details>
<summary><strong>Display settings (MeshCore 1.19)</strong></summary>

Set on the companion command line, e.g. in CLI rescue mode (see above) with a serial terminal over USB:

| Command | What it does |
|---|---|
| `set ui.auto_off_delay <s>` | Screen off after s seconds without a key press (0 = never) |
| `set ui.auto_off_blank 0` / `1` | E-Ink: keep the last picture when the screen turns off / clear it |
| `set ui.auto_off_keep_msgs 0` / `1` | Do not clear the screen while a message is shown (1) |
| `set ui.backlight_delay <s>` | Light after the light button: seconds; 0 = only while held, -1 = always on, -2 = off |
| `set ui.backlight_on_keys 0` / `1` · `set ui.backlight_on_msgs 0` / `1` | Light also on every key / on new messages |
| `set ui.max_partial <n>` | E-Ink: partial refreshes before a full one |
| `set ui.nd_name 0` / `1` | Repeaters page: keys / names |

`get ui.…` shows the current value.

</details>

**ThinkNode M1 GPS switch:** the GPS only runs when the hardware switch **and** the GPS setting are on. Turning the switch on also turns the setting on.

**ThinkNode M1 V2:** newer units (marked "V2" on the packaging) have a different GPS chip that MeshCore does not support yet. The device shows "GPS switch is off" even when it is on; everything else works.

### T1000-E and MeshTracker X1 (no display)

Both work the same; the X1 also vibrates when Off-Grid or tracking is switched and on an SOS alarm, and has its own [LED](#meshtracker-x1-led).

| Button | Action |
|---|---|
| 1× | Acknowledge an SOS alarm |
| 1× + hold 5 s | Send SOS (see below) |
| 2× | Send an advert now |
| 3× | Buzzer on/off |
| 4× | GPS and tracking (GPS-Share) on/off together (saved, survives a restart) |
| 5× | Off-Grid on/off (saved, survives a restart) |
| Long press | Power off (within the first 8 s after power-on: CLI rescue mode) |

**Sending SOS:** press once, then press again within half a second and **hold**. The buzzer beeps faster and faster and the LED blinks along. After 5 seconds the SOS is sent (one long tone). Release earlier to cancel (short descending tone) — nothing is sent. Three short low tones mean no SOS channel was found. A normal long press without a click before still powers off.

**4×** switches GPS and tracking together: if both are on, both go off; otherwise both go on. GPS without tracking can still be set in the MeshCore app.

Every action answers with a tone, even when the buzzer is muted:

| Tone | Meaning |
|---|---|
| Ascending (c → e) | Turned on (GPS + tracking, buzzer, Off-Grid) |
| Descending (e → c) | Turned off / SOS countdown cancelled |
| Double beep | Advert sent |
| Faster and faster beeps | SOS countdown (click + hold) |
| Long tone | SOS sent |
| Three short low tones | SOS not sent — no SOS channel |
| Continuous siren | SOS alarm received — press once to acknowledge |

**Status LED (T1000-E):**

| LED | Meaning |
|---|---|
| On for 2 s | Starting |
| Short flash every 4 s | Normal |
| Soft pulse every 4 s | Tracking on (GPS + GPS-Share) |
| Blinking faster and faster | SOS countdown |
| Fast blinking | SOS alarm received |

Off-Grid, charging and low battery are not shown on the T1000-E LED.

<a id="meshtracker-x1-led"></a>**MeshTracker X1 LED** (RGB): a short flash every 4 s — green normally, amber in Off-Grid; while tracking it breathes slowly in the same colour instead. A red second flash means low battery. On the charger it pulses red, and shows dim steady green when full. SOS countdown and alarm blink red.

To check the Off-Grid state: press 5× and listen (ascending = was off, now on; descending = was on, now off), then press 5× again to return to the original state.

## Features

### GPS Tracking & Auto-Advert

The **Heard** page shows every node heard recently. The **Group** page shows your favourites (contacts with a star in the MeshCore app), nearest first, with the distance to you, when they were last heard and how many hops away they are. The menu lists all of them; the detail page per favourite adds their coordinates and status and lets you write to them. The distance needs a position from them and a fresh fix of your own.

**GPS duty cycle.** While GPS is on, the receiver takes a fix every 2 minutes and sleeps in between — the same approach Meshtastic uses. The search time adapts to the sky the receiver can see (short indoors, longer under open sky), and all satellite systems the chip supports (GPS, GLONASS, Galileo, BeiDou) are used. On the T1000-E this gave about 2–2½ days with GPS on in our tests (no exact current measurement). Devices whose GPS cannot be switched off keep it running.

**Tracking (GPS-Share on).** Your node sends its position when it matters instead of on a fixed timer:

| When | What is sent |
|---|---|
| First fix after GPS-Share or GPS is switched on | Advert with position |
| You moved ≥ 100 m since the last sent position | Advert with position, at most every 2 min |
| Moving fast (≥ 30 km/h, e.g. by car or bike) | Fix every 60 s, adverts at most every 60 s |
| Nothing changed for 10 min | Heartbeat advert (with position if the last fix is ≤ 2 min old) |

In normal mode adverts are sent **zero-hop** — they only reach nodes in direct range and add no load to the wider network. In Off-Grid mode they are flooded, so the whole group sees them. A position is only included when the fix is at most 2 minutes old — never stale or cached coordinates.

### Off-Grid Mode

A long press on the **Radio** page (5× on the T1000-E and X1) switches your node to a **separate Off-Grid frequency** and turns on **Client Repeat**, so every FieldMesh node in your group relays for the others — useful in the mountains, at a festival or anywhere without mesh infrastructure. Your normal radio settings are saved and restored when you switch back. Switching sends an advert right away so nearby nodes know. The app's *Repeat* switch stays in step: turning Repeat off in the app brings your normal settings back, like switching Off-Grid off on the device.

The region is picked automatically from your normal frequency — one firmware for all regions:

| Your normal frequency | Off-Grid uses |
|---|---|
| below 900 MHz (EU/UK) | **869.4625 MHz** / BW125 / SF11 / CR5 (EU sub-band g3: 500 mW ERP, 10 % duty cycle) |
| 900 MHz and above (US/AU) | **916.4625 MHz** / BW125 / SF11 / CR5 |

Off-Grid does not overlap with your normal MeshCore network: the EU/UK Narrow preset, for example, runs on 869.618 MHz / BW62.5 — there is a ~62 kHz gap. In Off-Grid you only see nodes that are also in Off-Grid.

FieldMesh also limits the Client Repeat frequency ranges of upstream MeshCore to legal values: EU 433.050–434.790 MHz, EU 869.400–869.650 MHz (sub-band g3), US/AU 915–928 MHz.

> [!WARNING]
> Off-Grid has no frequency for other regions (e.g. India, Japan, Korea). Do not use Off-Grid there.

#### Smarter relaying in Off-Grid

With many devices close together (festival, camp, ski area) everyone relaying at once used to fill the channel. FieldMesh uses the **managed flooding of Meshtastic**: devices wait for a free channel, devices that hear the sender weakly (further away) relay first, and a device drops its relay of an **advert** if it hears that another one already sent it. **Messages and SOS are always relayed.** A FieldMesh Repeater relays last, so a badly placed box fills gaps instead of talking over the group. In our simulations 20 devices got the delivery that 10 devices had before, with half the airtime.

What you notice: messages take a few seconds longer per hop (about 1–22 s instead of 0–4 s), and direct messages get more time for the delivery confirmation. Counters: Radio page (`Flood TX`, `Relay skipped`; `Skip` on the Wio Tracker L1), dashboard → Network on the repeater. Normal operation (Off-Grid off) is unchanged, and older FieldMesh or stock MeshCore devices in the same Off-Grid network keep working.

### SOS

On the SOS page, a long press opens a two-step confirmation (protection against accidental triggering). On the T1000-E: click once, then press again and hold for 5 seconds (see [T1000-E](#t1000-e-and-meshtracker-x1-no-display)). FieldMesh sends to the channel whose name contains "sos" (case-insensitive, e.g. `#sos`) — set one up in the MeshCore app first. The message carries your position and battery level:

```
!SOS 48.7758,9.1829 bat78%
!SOS no GPS bat78%
```

The position is used if the last fix is at most 2 minutes old. Sending an SOS switches the GPS on if it was off, and it stays on afterwards. For 10 minutes after sending, the GPS runs without pause; if the first SOS went out without a position, it is sent once more as soon as a fix is available. ThinkNode M1: if the hardware GPS switch is off, the display shows "GPS switch is off!" — turn it on within the 10 minutes and the SOS is still resent with position. Switching Off-Grid on or off (or changing the radio settings) drops a pending resend, so it never goes out into a network that did not get the first SOS.

**Receiving:** an `!SOS` message **in an SOS channel** triggers a buzzer alarm that overrides quiet mode and loops until you acknowledge it. The alarm fills the screen with the sender's name, their distance (if your own fix is fresh, otherwise their coordinates) and their battery level; the T1000-E LED blinks fast. Normal messages are held back while the alarm is active. `!SOS` in any other channel (e.g. Public) is shown as a normal message — no alarm.

### Messages without a phone

**Reading (all devices with a display).** While the app is not connected, received messages are kept on the device (up to 32, in RAM). The Start page shows how many are new and the latest favourite; a message from a favourite pops up by itself. The Messages menu shows all messages or favourites only, one at a time, newest first, with sender, channel or `[DM]`, time and text; long messages scroll. Stepping on removes the message you have read from the device; *Delete all* is in the menu. The MeshCore app always gets every message, whatever you read or delete on the device.

**Answering and writing.** A message from a favourite can be answered right from the message or the pop-up — a channel message goes back to the same channel, a direct message as a direct message. To start a direct message: Group → menu → *All favourites* → pick one → detail page.

- **Wio Tracker L1:** a keyboard, up to 20 characters — OK types, holding OK sends. *Send message* in the Messages menu writes to a channel.
- **ThinkNode M1, T-Echo:** six quick replies (OK, On my way, Wait for me, Where are you?, At the meeting point, Need help), in English or German — switch under *Quick replies* in the Messages menu.

Direct messages are retried like in the app: four times direct and once as flood, or three floods if no path is known. The detail page shows `sending 2/5`, `delivered` or `failed`. What you send does not appear in the message history.

### Identity backup

FieldMesh keeps a copy of the node identity (`/_main.id`) and settings (`/prefs.json`) in a second file system: the external QSPI flash on the ThinkNode M1 and Wio Tracker L1, a separate area of the internal flash on the T1000-E. If the main copy is lost (for example after an update), it is restored automatically at the next start.

A factory reset from the app or CLI also clears the backup — that is how you really start over. BLE pairings are not part of the backup.

### Block list

A node that keeps flooding adverts — for example with a fake position that zooms your map out — can be blocked. Its adverts are then ignored: it is not added as a contact again and does not show up in the app or on the device. Only your device ignores it; in Off-Grid you still relay its packets for the others.

You use it from the MeshCore app. The commands are caught by FieldMesh and never sent:

| In the app | What happens |
|---|---|
| Direct message `!block` to the contact | Blocks it. Then delete the contact once — it will not come back |
| Log in to a repeater, room or sensor with the password `!block` | Blocks that node (the app shows the login as failed — that is expected) |
| `!blocklist` in any channel | Shows the list (only on your device) |
| `!unblock <n>` / `!unblock all` in any channel | Removes one entry / all; the node returns with its next advert |

Up to 8 nodes; the list survives restarts and updates. Messages that only start with `!block` (e.g. "!block the road") are sent normally.

## FieldMesh Repeater (Station G2, Heltec V4)

<p align="center">
  <img src="docs/FieldMesh/images/repeater_dashboard_board.png" width="24%">
  <img src="docs/FieldMesh/images/repeater_dashboard_nodes.png" width="24%">
  <img src="docs/FieldMesh/images/repeater_dashboard_radar.png" width="24%">
  <img src="docs/FieldMesh/images/repeater_dashboard_network.png" width="24%">
</p>

The FieldMesh Repeater turns a **Station G2** or a **Heltec V4** into a base station for a camp, a festival or a multi-day tour — for example in a box with a power station. It is a normal MeshCore repeater (all repeater settings and CLI commands work as usual) with these additions:

- **Off-Grid** — switch the whole repeater to the Off-Grid frequency of your FieldMesh nodes and back, from the menu, the CLI or the dashboard
- **Message board** — a room server as a **second identity** next to the repeater (own name and key, e.g. "BaseCamp"); the repeater keeps repeating
- **Room commands** — `!weather`, `!sun`, `!ping`, `!status` for everyone, `!commands` and `/<CLI command>` for the repeater admin, right from the room chat
- **SOS on the board** — SOS messages heard in your SOS channels appear on the board and in the dashboard
- **WiFi dashboard** — an open WiFi for phones with board, SOS, nodes (list and radar), network statistics and setup
- **Weather** — phones in the WiFi that have mobile data load a 48 h forecast for the box; `!weather` (or `!wetter` in German) answers in the room even when nobody has internet out in the field
- **Sun times** — `!sun` (or `!sonne` in German) gives sunrise, sunset and how long there is light outside, computed on the box from its position, completely offline

FieldMesh never changes the transmit power — keep the manufacturer's recommended setting for your board.

### Getting started

1. **Install** the FieldMesh Repeater — see [Install & update](#install--update). Coming from a stock MeshCore repeater: back up the key first.
2. **Set the repeater up as usual** (name, admin password, radio preset, location) with the MeshCore app or the CLI. Set the box position with `set lat` / `set lon` or later in the dashboard — it is needed for distances, the radar, the weather and the sun times.
3. **Turn on the board:** `set roomserver BaseCamp` (or *Room* in the menu on the display). Optional password: `set room.pass <pw>`.
4. **Turn on the WiFi dashboard:** `set wifi on` (or *WiFi* in the menu on the display). The WiFi is named after the room (or after the repeater while the room is off).
5. **Stick a QR code on the box** pointing to `http://192.168.4.1`. Phones join the WiFi, open the address and are moved on to `http://<room name>.local` where supported (e.g. "BaseCamp" → `http://basecamp.local`).
6. **Optional:** log in under *Setup* with the repeater admin password, add your SOS channel (e.g. `#sos`) and star your team members in *Mesh*.

### Menu on the display

Station G2 and Heltec V4 with OLED. Short press = next page, double press = previous page, long press = action. The display always wakes up on the status page.

| Page | Long press |
|---|---|
| Status | — (mode, frequency, SF, BW, CR) |
| Off-Grid | Off-Grid on/off (EU/US picked automatically) |
| Room | Board on/off (shows clients and posts) |
| Room reset | Deletes posts, users and password; the name stays. Long press twice within 5 s |
| WiFi | Dashboard WiFi on/off (shows the WiFi name, `192.168.4.1` and connected phones) |
| Power | Turn off |

### The board (room server)

The room is a second identity with its own key and name, so the apps show it as a normal room server next to the repeater. Without a password everyone can read and write; with a password everyone who knows it. Changing the password logs everybody out. The board keeps the last 32 posts; posts and logged-in users survive a restart.

The box posts on its own: a short note when it starts ("Box started (…)") and every SOS heard in an SOS channel. Posts from the dashboard appear as "Name (WiFi)".

**Commands in the room chat** (from the MeshCore app; posts written in the dashboard go straight to the board and are not read as commands):

| Command | Who | Answer |
|---|---|---|
| `!help` | everyone | The user commands (one message, only to you) |
| `!weather` / `!wetter` | everyone | Weather for the box location, **to everyone** on the board — in English (`!weather`) or German (`!wetter`) |
| `!sun` / `!sonne` | everyone | Sunrise, sunset and daylight for the box location, **to everyone** on the board; `!sun tomorrow` / `!sonne morgen` for the next day |
| `!ping` | everyone | Signal check: SNR, RSSI and hops (only to you) |
| `!status` | everyone | Uptime, mode, frequency, users, posts, box temperature (only to you) |
| `!commands [topic]` | repeater admin | CLI commands by topic: `room`, `radio`, `wifi`, `sos`, `team`, `weather`, `sun` |
| `/<CLI command>` | repeater admin | Runs any repeater CLI command remotely, e.g. `/get radio`, `/set offgrid on` |

"Repeater admin" means: your device is logged in to the **repeater** as admin. The room itself has no admin login. Commands are not posted on the board.

### WiFi dashboard

The dashboard is an open WiFi on the box (up to 10 phones) and a web page that works without internet. It updates live without reloading — open rows, zoom levels and half-typed text stay where they are. Light, dark or automatic theme (per phone).

| Tab | What you see |
|---|---|
| **Board** | Posts with time; write to the board from the phone; SOS banner |
| **SOS** | SOS messages heard by the box with position, distance and direction from the box, battery, "Open in map app" |
| **Mesh → Nodes** | Your team first ("Show all" for everyone), sorted by last heard or distance; list or radar (250 m – 10 km); team members not heard for 30 min are dimmed. "Last heard" counts adverts and also logins, posts and keep-alives to the room or the repeater |
| **Mesh → Network** | Box status, activity of the last hour, airtime, packet types, neighbour repeaters, hash collisions, live packets |
| **Setup** | Theme; after login with the repeater admin password: Off-Grid, room (name, password, clean up), SOS channels, box position, weather, time zone, firmware update, WiFi off |

There is **no captive portal**: the WiFi tells phones that it has no internet (like a printer), so phones keep using mobile data for everything else and people who only see the WiFi name are not led to the dashboard. Phones that open the page set the box clock (the box has no battery-backed clock; it only ever moves forward) and its time zone.

**Box position:** in *Setup* paste coordinates or a map link — e.g. from Apple Maps (blue dot → share or copy the coordinates) or Google Maps. Decimal degrees with point or comma, degrees/minutes/seconds and N/S/E/W (or German O for east) are understood; short links (`maps.app.goo.gl`) are not.

**Team:** stars (favourites) are set by the admin after logging in. Team members and their last known data (name, position, last heard) survive a restart; other heard nodes are kept in RAM only.

### Weather

The box has no internet. Every phone that opens the dashboard and has mobile data loads the forecast for the box location from [Open-Meteo](https://open-meteo.com) in the background when the data on the box is older than 3 hours — nobody has to do anything (or tap *Load now* in *Setup*). The box stores the next 48 hours and builds the answer from them at the moment someone asks, so one download is enough for about two days. `!weather` answers in English (°C and km/h, or °F and mph for US users — *Setup → Weather* or `set weather.units imperial`), `!wetter` in German:

```
Weather: 16°C, mostly sunny. Rain from 17:00 (80 %). Night 8°C, tomorrow 8–16°C.
Weather: 12°C, rain. Dry from about 19:00. Gusts up to 55 km/h from 15:00. Night 7°C, tomorrow 7–12°C.
Wetter: 16°, meist sonnig. Regen ab 17 Uhr (80 %). Nacht 8°, morgen 8–16°.
```

The answer gives the weather now, the most important event of the next 12 hours (thunderstorm, rain or snow, "possible" from 30 %, otherwise how long it stays dry), gusts above 50 km/h, the night low and tomorrow's range, and the age of the data when it is older than 6 hours. The weather location is the box position, or other coordinates set in *Setup* or with `set weather.loc`.

### Sun times

`!sun` (English) and `!sonne` (German) answer on the board with sunrise, sunset and **daylight until** — the end of civil twilight, when it gets too dark outside without a lamp. Add `tomorrow` / `morgen` for the next day:

```
Sun Nov 4: sunrise 07:15, sunset 16:58, daylight until 17:32
Sonne 05.11.: Aufgang 07:16, Untergang 16:57, Tageslicht bis 17:30
Sun Jun 21: sunrise 03:02, sunset 23:38, light all night
```

Everything is computed on the box from the box position and its clock — no internet, no phone with mobile data. Midnight sun and polar night are answered as such. The times are within about a minute of astronomical tables; real sunrise behind mountains or trees is of course later.

**Time zone:** every phone that opens the dashboard hands over its time zone together with the clock, including the daylight saving rule, so the times stay right after a change even without a phone. Without a phone choose it in *Setup → Box* or with `set tz`. As long as the box knows no time zone, the answer is in UTC and says so.

### What survives a restart

| Kept | Lost (RAM only) |
|---|---|
| Repeater settings, Off-Grid state, room (name, password, posts, users), WiFi on/off, SOS channels, team with last known data, weather forecast, time zone, clock (as a high-water mark, saved every 5 min) | Other heard nodes, SOS list in the dashboard (the SOS posts on the board stay), statistics |

### CLI reference

All MeshCore repeater commands work as usual. FieldMesh adds:

<details>
<summary><strong>FieldMesh repeater commands</strong></summary>

| Command | What it does |
|---|---|
| `set offgrid on` / `off` · `get offgrid` | Off-Grid on/off (frequency from the normal frequency: EU 869.4625 / US 916.4625 MHz); normal settings are restored. `get offgrid` also shows the relays sent late |
| `set roomserver <name>` | Board on with this name |
| `set roomserver on` / `off` · `get roomserver` | Board on (last name, else the repeater name) / off |
| `set room.pass <pw>` · `get room.pass` | Room password; `set room.pass` without a password = open. Logs everybody out |
| `room.reset` | Deletes posts, users and password; name and key stay (same as the menu) |
| `room.clear posts` / `users` / `pass` / `name` | Deletes only that part (`name`: back to the repeater name) |
| `room.delete` | Deletes everything incl. name and key and turns the room off; the next `on` starts a new room |
| `channel.add #name` | Listens to a hashtag channel |
| `channel.add <name> <32 hex key>` | Listens to a private channel |
| `channel.del <name>` · `get channels` · `get sos` | Remove a channel / list channels / last SOS heard |
| `team.add <name>` · `team.del <name>` · `get team` | Team members (stars in the dashboard) |
| `team.key <12 hex> on` / `off` · `get nodes` | Team by key prefix / nodes heard |
| `set wifi on` / `off` · `get wifi` | WiFi dashboard on/off (saved) |
| `set weather.loc <lat>,<lon>` / `box` · `get weather` | Weather location: other coordinates / box position; status of the data |
| `set weather.units metric` / `imperial` | `!weather` in °C and km/h (default) or °F and mph; `!wetter` is always metric |
| `set tz <rule>` / `none` · `get tz` | Time zone for `!sun` as a POSIX rule, e.g. `set tz CET-1CEST,M3.5.0,M10.5.0/3`; `none` = UTC. Usually set by the phones in the dashboard |
| `start ota` | With the dashboard on: points to *Setup → Firmware update*; otherwise the upstream OTA |

A channel whose name contains "sos" is an SOS channel: `!SOS` messages there go to the board and the SOS tab. Up to 8 channels.

All normal MeshCore repeater commands work as well, e.g. `set ro.password <pw>` (MeshCore 1.19): a login with this password may look at the repeater in the app but change nothing. It applies to the repeater, not to the room.

</details>

## Building from source

FieldMesh builds the same way as MeshCore, with [PlatformIO](https://platformio.org). No additional dependencies beyond what MeshCore already requires.

| Device | Environment |
|---|---|
| ThinkNode M1 | `ThinkNode_M1_companion_radio_ble` |
| Wio Tracker L1 | `WioTrackerL1_companion_radio_ble` |
| T1000-E | `t1000e_companion_radio_ble` |
| Station G2 (FieldMesh Repeater) | `Station_G2_fieldmesh_repeater` |
| Station G3 ESP32 (FieldMesh Repeater, untested) | `Station_G3_ESP32_fieldmesh_repeater` |
| Heltec V4 (FieldMesh Repeater) | `heltec_v4_fieldmesh_repeater` |
| LilyGo T-Echo | `LilyGo_T-Echo_companion_radio_ble` |
| Heltec T114 (untested, display) | `Heltec_t114_companion_radio_ble` |
| RAK WisMesh Pocket V2 (untested, display) | `RAK_4631_companion_radio_ble` |
| SenseCAP MeshTracker X1 | `MeshTracker_X1_companion_radio_ble` |
| RAK WisMesh Tag (untested, no display) | `RAK_WisMesh_Tag_companion_radio_ble` |
| ThinkNode M3 (untested, no display) | `ThinkNode_M3_companion_radio_ble` |
| Heltec Mesh Node T1 (untested) | `Heltec_t1_companion_radio_ble` |

`…_companion_radio_usb` environments connect to the app over USB instead of BLE.

```
pio run -e ThinkNode_M1_companion_radio_ble
pio run -e Station_G2_fieldmesh_repeater                 # firmware.bin = update file
pio run -e Station_G2_fieldmesh_repeater -t mergebin     # firmware-merged.bin = full image (0x0)
```

Your own builds show the FieldMesh version **dev**. To put a version on them, set it as a build flag (the release workflow does the same):

```
PLATFORMIO_BUILD_FLAGS="-DFIELDMESH_VERSION='\"v2.4.0-mybuild\"'" pio run -e ThinkNode_M1_companion_radio_ble
```

**Which version is on my device?** The splash screen shows it (devices with a display). In the app the firmware version reads like `v1.19.0-fm2.4.0` (MeshCore 1.19.0, FieldMesh 2.4.0) – also on devices without a display; on the repeater also via `ver` and on the dashboard (Network).

**Untested devices** (marked above; also Wio Tracker L1 E-Ink and L1 1W) build without errors but have not run on hardware yet — build them yourself, no prebuilt firmware. They run the FieldMesh core (Off-Grid via the app, block list) with the standard MeshCore screen and buttons; the FieldMesh screens and button functions are switched on per device once someone tests it. Test reports are very welcome.

The code is written to be portable: hardware-specific pins are in `variant.h`, the layout uses runtime display size checks, and joystick-specific UI behaviour is guarded by `#if UI_HAS_JOYSTICK`. If you test FieldMesh on another device, please share your findings in [Discussions → Hardware](../../discussions/categories/hardware).

## Limitations & Known Issues

- Prebuilt firmware only for devices tested on hardware: ThinkNode M1, Wio Tracker L1 Pro, T1000-E and Station G2 (by me), LilyGo T-Echo, MeshTracker X1 and Heltec V4 (by the community)
- Off-Grid knows EU/UK and US/AU frequencies only — do not use it in other regions (e.g. India, Japan, Korea)
- SOS needs a channel whose name contains "sos" — for sending and for the alarm
- The Group page shows favourites only (star in the MeshCore app)
- The block list holds up to 8 nodes and is managed from the app only
- The message history is RAM-only — it is empty after a restart (on purpose)
- Writing on the device: free text only on the Wio Tracker L1 (20 characters); the ThinkNode M1 and T-Echo send quick replies to favourites. Sent messages are not shown in the history
- Repeater: switching from a stock repeater changes the partition table — back up the key first (see [Install & update](#install--update))
- Repeater: the dashboard WiFi is open (no password) — anyone in range can read the board and see node positions; setup actions need the admin password
- Repeater: weather only arrives when a phone with mobile data opens the dashboard; some Android phones keep all traffic on the box WiFi and cannot load it
- Repeater: sun times use the box clock — after a power cut it continues from the last saved time and stays behind until a phone opens the dashboard (no GPS, no battery-backed clock)

## FAQ

### Installing and updating

<details>
<summary><strong>Which file do I need?</strong></summary>

None, if you use the [FieldMesh Web Flasher](https://fieldmesh-radio.github.io/FieldMesh/) — it picks the right file. For a manual install: `.zip` for the trackers, `…_full.bin` for the repeaters (Station G2, Heltec V4). The `…_update.bin` is only for updating a running FieldMesh Repeater from its dashboard. See [Supported devices](#supported-devices).

</details>

<details>
<summary><strong>Will I lose my contacts, settings or identity when updating?</strong></summary>

Not when you update FieldMesh 2.x — neither the web flasher nor the dashboard update erases anything. Back up your private key first if you come from a stock MeshCore repeater on the Station G2 or from FieldMesh 1.x (formerly V5.x); in those cases identity and settings can be lost. See [Install & update](#install--update).

</details>

<details>
<summary><strong>Can I flash from my phone?</strong></summary>

No. Flashing over USB needs Chrome or Edge on a computer (Windows, macOS, Linux). A running FieldMesh Repeater can be updated from a phone through its dashboard.

</details>

<details>
<summary><strong>The web flasher does not find my device or "Start update mode" does nothing</strong></summary>

Use a USB data cable (some cables only charge) and close other programs that use the port (e.g. a serial monitor or the MeshCore app over USB). If *Start update mode* does nothing, put the device into update (DFU) mode by hand — see the device's manual — then click *Flash*. Station G2: hold the download button, press reset briefly, release, then click *Flash* again (Heltec V4: PRG and RST).

</details>

<details>
<summary><strong>Repeater: an update over USB has no effect</strong></summary>

The box probably runs from its second app slot after an update from the dashboard, and the update file was written to the first one (this happens with the MeshCore Flasher). Use the FieldMesh Web Flasher, update from the dashboard again, or flash the full image at 0x0 with esptool-js. See [Updating the repeater](#updating-the-repeater).

</details>

### Tracking & GPS

<details>
<summary><strong>Why is someone missing on the Group page, or shown without a distance?</strong></summary>

The Group page only shows favourites — star the contact in the MeshCore app. A distance needs a position from them (GPS and GPS share on, with a fix) and a fresh fix of your own; otherwise you see "no position" or `---`.

</details>

<details>
<summary><strong>Why is my own position not shown or sent?</strong></summary>

Your device needs a GPS fix. Check that GPS is on (GPS page; 4× press on the T1000-E — switches tracking on too — and the hardware switch on the ThinkNode M1) and that the GPS page shows a fix. For tracking, GPS share must be on too (Group page → menu, or location sharing in the MeshCore app).

</details>

<details>
<summary><strong>Why does my GPS show no fix for a moment?</strong></summary>

The GPS sleeps between fixes to save battery and wakes up shortly before the next one (every 2 minutes). Indoors it only searches briefly; under open sky it searches longer. Open the GPS page to keep it awake while the display is on.

</details>

<details>
<summary><strong>Why is the distance to other nodes inaccurate?</strong></summary>

It is a rough estimate: it is calculated once when a position is received and not updated continuously, to save energy. GPS accuracy also depends on the surroundings.

</details>

### Off-Grid

<details>
<summary><strong>What is Off-Grid mode and when should I use it?</strong></summary>

Off-Grid switches your node to a separate frequency and turns on Client Repeat, so every FieldMesh node in your group relays for the others. Use it where there is no mesh infrastructure (mountains, remote areas), for a closed group, or to keep a busy group off the main network. Your normal radio settings are saved and restored when you switch back. See [Off-Grid Mode](#off-grid-mode).

</details>

<details>
<summary><strong>Why do I see fewer nodes — or none from the wider network?</strong></summary>

Off-Grid is probably on. In Off-Grid you only see nodes that are also in Off-Grid; messages from the main mesh do not reach you. Switch Off-Grid off to get back to the normal network.

</details>

<details>
<summary><strong>Can I change the Off-Grid frequency?</strong></summary>

It is picked automatically from your normal frequency: below 900 MHz the EU frequency (869.4625 MHz), from 900 MHz the US frequency (916.4625 MHz). Other frequencies can only be set in the code (`OffGrid.h`). Do not use Off-Grid in other regions.

</details>

### SOS

<details>
<summary><strong>How do I send an SOS?</strong></summary>

Create a channel whose name contains "sos" (e.g. `#sos`) in the MeshCore app — on your device and on your group's. Then: SOS page → long press → confirm in two steps; on the T1000-E click once, then press again and hold for 5 seconds. Details: [SOS](#sos).

</details>

### Messages

<details>
<summary><strong>Where are received messages stored? Does clearing them affect the app?</strong></summary>

Up to 32 messages are kept in RAM and are gone after a restart — on purpose, the device is not a message store. The history on the device is only a display copy: reading or clearing it never affects the MeshCore app, which still gets all messages. The counter on the Start page counts the messages you have not stepped through on the device.

</details>

<details>
<summary><strong>Can I send messages without the app?</strong></summary>

Yes. The Wio Tracker L1 writes to channels and to favourites with its keyboard (up to 20 characters); the ThinkNode M1 and T-Echo answer favourites with quick replies. See [Messages without a phone](#messages-without-a-phone).

</details>

### Repeater

<details>
<summary><strong>Why does the dashboard not open by itself when I join the WiFi?</strong></summary>

On purpose. The box has no captive portal: phones see a WiFi without internet and keep using mobile data. Open `http://192.168.4.1` (QR code on the box); the page then moves on to `http://<room name>.local` if your phone supports it.

</details>

<details>
<summary><strong>The weather says "no data yet" — why?</strong></summary>

No phone with mobile data has opened the dashboard since the box location was set. Open the dashboard with mobile data on, or tap *Load now* in *Setup → Weather*. The box also needs a position (*Setup → Box position*) or a weather location.

</details>

## How FieldMesh is made

FieldMesh is my project: I decide what it does, design the interface, test on my own devices and decide what gets released. The code is written together with Claude (Anthropic) as a coding assistant, visible through the `Co-Authored-By` lines in the commits. Every version starts with a written plan, the FieldMesh logic is unit-tested, CI builds all devices, and prebuilt firmware only exists for devices it has run on.

## Contributing

Questions, test reports from other hardware, ideas and code are all welcome — where each goes and how to contribute code: [CONTRIBUTING.md](.github/CONTRIBUTING.md). The more platforms this works on, the better.

## Relationship to MeshCore

FieldMesh is a fork of [MeshCore](https://github.com/meshcore-dev/MeshCore). It is not affiliated with or endorsed by the MeshCore project. The goal is to stay close to upstream and periodically merge new releases — FieldMesh logic lives in its own files where possible, and upstream files only carry small, marked hooks. Semantic compatibility after upstream changes still requires manual review. Every touchpoint and the sync procedure are listed in [UPSTREAM_SYNC.md](UPSTREAM_SYNC.md).

## License

MIT, like MeshCore ([license.txt](license.txt)). The firmware files also contain third-party libraries under their own licenses — the ThinkNode M1 files include GxEPD2 (GPL-3.0). Details: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/FieldMesh/brand/topo-dark.svg">
    <img src="docs/FieldMesh/brand/topo-light.svg" alt="" width="100%">
  </picture>
</p>

<p align="center"><i>FieldMesh — MeshCore for the field.</i></p>
