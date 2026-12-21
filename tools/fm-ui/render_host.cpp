// Host renderer for the FieldMesh UI building kit (src/helpers/ui/fieldmesh).
// Draws every page/screen with the data of the prototype's "normal" scenario and writes one PGM per
// scene, so the C++ drawing can be compared pixel by pixel with the prototype (claude/uiproto).
//   g++ -std=c++17 -I src tools/fm-ui/render_host.cpp -o /tmp/fm_render && /tmp/fm_render out_dir
#include <cstdio>
#include <string>
#include <vector>
#include "helpers/ui/fieldmesh/FmPages.h"

static std::string g_out;

static void save(const FmCanvas& c, const char* dev, const char* name, bool oled) {
  std::string fn = g_out + "/" + dev + "_" + name + ".pgm";
  FILE* fp = fopen(fn.c_str(), "wb");
  fprintf(fp, "P5\n%d %d\n255\n", c.width(), c.height());
  for (int y = 0; y < c.height(); y++)
    for (int x = 0; x < c.width(); x++) fputc(c.get(x, y) == oled ? 255 : 0, fp);
  fclose(fp);
}

static const FmPageTab PAGES[] = { { &fmIcon16_home }, { &fmIcon16_people }, { &fmIcon16_fm_marker }, { &fmIcon16_signal },
                                   { &fmIcon16_target }, { &fmIcon16_rss }, { nullptr } };
static const char* TITLES[] = { "Tobi M1", "Heard", "Group", "Radio", "GPS", "Repeaters", "SOS" };

static const FmHeardRow HEARD[] = { { "Anna", 180 }, { "Dana", 240 }, { "Ben Wanderer", 360 }, { "Elisabeth-Charlotte", 540 },
                                    { "Gipfel Repeater", 720 }, { "Chris", 1800 } };
static const FmFavRow FAVS[] = {
  { "Anna", 180, 1, true, 115, "48.71301, 9.00211", nullptr },
  { "Elisabeth-Charlotte", 540, 0, true, 320, "48.71460, 8.99870", nullptr },
  { "Ben Wanderer", 360, 2, true, 731, "48.71820, 9.00950", nullptr },
  { "Chris", 1800, 1, true, 2400, "48.69350, 9.01470", nullptr },
  { "Gabi", 2700, 4, true, 5800, "48.76350, 9.03420", nullptr },
  { "Dana", 240, 3, false, 0, nullptr, nullptr },
  { "Fritz", 7200, -1, false, 0, nullptr, nullptr },
};
static const FmRepeaterRow REPS[] = { { "Gipfel Repeater", 4.0f, 6.5f }, { "Rep Sindelfingen", -6.0f, -3.25f } };

int main(int argc, char** argv) {
  g_out = argc > 1 ? argv[1] : ".";
  static uint8_t buf[5000];
  for (int dev = 0; dev < 2; dev++) {
    const bool big = dev == 0, joy = dev == 1;
    const char* dn = big ? "m1" : "l1";
    const int W = big ? 200 : 128, H = big ? 200 : 64;
    FmCanvas c(buf, W, H);
    FmFonts f = fmFonts(big);
    FmInputClass in = joy ? FM_INPUT_JOYSTICK : FM_INPUT_ONE_BUTTON;
    FmStatus st = { 78, false, true, true, true, false, true, false, false, false };

    auto frame = [&](const char* title, bool sub, int page, std::vector<FmHint> hints) {
      FmFrameSpec s = { title, sub, PAGES, 7, page, hints.data(), (int)hints.size(), st };
      return fmDrawFrame(c, f, s);
    };
    auto act = [&](const char* t, bool safe) { return std::vector<FmHint>{ { fmActionKey(in, safe), t } }; };

    FmArea a;
    a = frame(TITLES[0], false, 0, act("messages", true));
    fmDrawStart(c, f, a, { false, 3, 6, "Anna", 120, true, false }); save(c, dn, "p_start", !big);
    a = frame(TITLES[0], false, 0, act("messages", true));
    fmDrawStart(c, f, a, { true, 3, 6, "Anna", 120, true, false }); save(c, dn, "p_start_app", !big);
    a = frame(TITLES[1], false, 1, act("send advert", false));
    fmDrawHeard(c, f, a, HEARD, 6); save(c, dn, "p_heard", !big);
    a = frame(TITLES[2], false, 2, act("menu", false));
    fmDrawGroup(c, f, a, FAVS, 7, true); save(c, dn, "p_track", !big);
    a = frame(TITLES[3], false, 3, {});
    fmDrawRadio(c, f, a, { "869.618", "62.5", 8, 8, 22, -112, false, 2, 0 }); save(c, dn, "p_radio", !big);
    a = frame(TITLES[4], false, 4, act("GPS off", true));
    fmDrawGps(c, f, a, { true, true, 9, "48.71234", "9.00123", "450 m" }); save(c, dn, "p_gps", !big);
    a = frame(TITLES[5], false, 5, act("search", true));
    fmDrawRepeaters(c, f, a, nullptr, 0, false); save(c, dn, "p_disc", !big);
    a = frame(TITLES[5], false, 5, act("search", true));
    fmDrawRepeaters(c, f, a, REPS, 2, true); save(c, dn, "p_disc2", !big);
    a = frame(TITLES[6], false, 6, act("SOS", false));
    fmDrawSosPage(c, f, a); save(c, dn, "p_sos", !big);

    if (!big) {
      FmFrameSpec s = { TITLES[2], false, PAGES, 7, 2, nullptr, 0, st };
      std::vector<FmHint> h = act("menu", false); s.hints = h.data(); s.nHints = 1;
      a = fmDrawFrame(c, f, s); fmDrawGroup(c, f, a, FAVS, 7, true);
      fmDrawCarousel(c, PAGES, 7, 2, 0); save(c, dn, "nav_l1", true);
    }

    std::vector<FmHint> menuH = joy ? std::vector<FmHint>{ { FM_KEY_OK, "select" } }
                                    : std::vector<FmHint>{ { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "ok" } };
    std::vector<FmMenuItem> mm = { { "All messages", &fmIcon16_envelope_closed, &fmIcon8_envelope_closed, FM_MENU_COUNT, 3, false },
                                   { "Favourites", &fmIcon16_star, &fmIcon8_star, FM_MENU_COUNT, 3, false } };
    if (joy) mm.push_back({ "Send message", &fmIcon16_comment_square, &fmIcon8_comment_square, FM_MENU_PLAIN, 0, false });
    mm.push_back({ "Back", &fmIcon16_chevron_left, &fmIcon8_chevron_left, FM_MENU_PLAIN, 0, false });
    a = frame("Messages", true, 0, menuH);
    fmDrawMenu(c, f, a, mm.data(), (int)mm.size(), 0); save(c, dn, "msgmenu", !big);

    std::vector<FmHint> viewH = joy ? std::vector<FmHint>{ { FM_KEY_DOWN, "next" }, { FM_KEY_BACK, "back" } }
                                    : std::vector<FmHint>{ { FM_KEY_PRESS, "next" }, { FM_KEY_2X, "back" } };
    a = frame("Public", true, 0, viewH);
    fmDrawMessage(c, f, a, { "Chris", true, 180, 2, 3, "Wir sind am Parkplatz, Treffpunkt 12 Uhr?" }, 0); save(c, dn, "msgview", !big);

    FmMenuItem gm[] = { { "All favourites", &fmIcon16_star, &fmIcon8_star, FM_MENU_COUNT, 7, false },
                        { "GPS share", &fmIcon16_fm_marker, &fmIcon8_fm_marker, FM_MENU_TOGGLE, 0, true },
                        { "Off-Grid", &fmIcon16_signal, &fmIcon8_signal, FM_MENU_TOGGLE, 0, false },
                        { "Back", &fmIcon16_chevron_left, &fmIcon8_chevron_left, FM_MENU_PLAIN, 0, false } };
    a = frame("Group", true, 0, menuH);
    fmDrawMenu(c, f, a, gm, 4, 1); save(c, dn, "settings", !big);

    a = frame("Send SOS 1/2", true, 0, { { FM_KEY_HOLD, "continue" }, { joy ? FM_KEY_BACK : FM_KEY_PRESS, "cancel" } });
    fmDrawSosSend(c, f, a, false, true); save(c, dn, "sossend", !big);
    a = frame("Send SOS 2/2", true, 0, { { FM_KEY_HOLD, "SEND" }, { joy ? FM_KEY_OK : FM_KEY_PRESS, "cancel" } });
    fmDrawSosSend(c, f, a, true, true); save(c, dn, "sossend2", !big);

    fmDrawSosAlarm(c, f, "Chris", "2.4 km", 64, true, joy); save(c, dn, "sosalarm", !big);

    a = frame("Favourites", true, 0, joy ? std::vector<FmHint>{ { FM_KEY_OK, "details" } }
                                         : std::vector<FmHint>{ { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "details" } });
    fmDrawFavList(c, f, a, FAVS, 7, 2, true); save(c, dn, "favlist", !big);
    a = frame("Anna", true, 0, joy ? std::vector<FmHint>{ { FM_KEY_OK, "write" }, { FM_KEY_BACK, "back" } }
                                   : std::vector<FmHint>{ { FM_KEY_PRESS, "next" }, { FM_KEY_2X, "back" } });
    fmDrawFavInfo(c, f, a, FAVS[0], true); save(c, dn, "favinfo", !big);

    a = frame("Group", false, 2, act("menu", false));
    fmDrawGroup(c, f, a, FAVS, 7, true);
    fmDrawToast(c, f, "Advert sent"); save(c, dn, "toast", !big);

    if (joy) {
      static const char* CH[] = { "Public", "#wanderfreunde", "#sos" };
      a = frame("Select channel", true, 0, { { FM_KEY_OK, "write" }, { FM_KEY_BACK, "back" } });
      fmDrawChannelSelect(c, f, a, CH, 3, 1); save(c, dn, "chansel", true);
      static const char* KB[] = { "1234567890.", "QWERTYUIOP", "ASDFGHJKL,", "ZXCVBNM_<~" };
      a = frame("To Public", true, 0, {});
      fmDrawKeyboard(c, f, a, KB, 4, 1, 2, "HALLO", 20); save(c, dn, "compose", true);
    }
  }
  // Station G2 repeater (prototype g2shots.js, scenario "normal")
  {
    static uint8_t gbuf[1024];
    FmCanvas c(gbuf, 128, 64);
    FmFonts f = fmFonts(false);
    static const FmPageTab RP[] = { { &fmIcon16_home }, { &fmIcon16_signal }, { &fmIcon16_chat }, { &fmIcon16_trash },
                                    { &fmIcon16_fm_wifi }, { &fmIcon16_fm_power } };
    static const char* RT[] = { "Gipfel Repeater", "Off-Grid", "Room server", "Room reset", "WiFi", "Power" };
    static const char* RH[] = { nullptr, "switch on", "switch off", "reset room", "switch off", "turn off" };
    static const char* RN[] = { "rstatus", "roffgrid", "rroom", "rreset", "rwifi", "rpower" };
    FmStatus st = { 0, false, false, false, false, false, true, true, true, true };
    FmRepView v = { "869.618", "62.5", 8, 8, false, "EU", true, "BaseCamp", 3, 12, true, "FieldMesh-Gipfel", 1, false };
    for (int p = 0; p < 6; p++) {
      FmHint h[1] = { { FM_KEY_HOLD, RH[p] ? RH[p] : "" } };
      FmFrameSpec s = { RT[p], false, RP, 6, p, h, RH[p] ? 1 : 0, st };
      FmArea a = fmDrawFrame(c, f, s);
      fmDrawRepeaterPage(c, f, a, p, v);
      save(c, "g2", RN[p], true);
    }
    FmHint h[1] = { { FM_KEY_HOLD, "again: RESET" } };
    FmFrameSpec s = { RT[3], false, RP, 6, 3, h, 1, st };
    FmArea a = fmDrawFrame(c, f, s);
    v.resetArmed = true;
    fmDrawRepeaterPage(c, f, a, FM_REP_RESET, v);
    save(c, "g2", "rreset_confirm", true);
  }
  return 0;
}
