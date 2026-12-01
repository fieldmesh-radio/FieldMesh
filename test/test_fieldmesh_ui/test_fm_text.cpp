// FieldMesh: tests for the UI text helpers and drawing kit (src/helpers/ui/fieldmesh/FmText.h, FmDraw.h,
// FmFrame.h, FmPages.h). The page layouts themselves were compared pixel by pixel with the clickable
// prototype using tools/fm-ui/render_host.cpp; these tests pin the rules that the layouts rely on.

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "helpers/ui/fieldmesh/FmPages.h"

namespace {
std::vector<uint8_t> buf(int w, int h) { return std::vector<uint8_t>(FmCanvas::bufferSize(w, h), 0); }
int countOn(const FmCanvas& c, int x0, int y0, int w, int h) {
  int n = 0;
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) n += c.get(x, y);
  return n;
}
}  // namespace

TEST(FieldMeshUiText, DisplayNameDropsEmojiAndTidiesSpaces) {
  char out[32];
  fmDisplayName(out, sizeof(out), "Ben Wanderer \xF0\x9F\x8F\x95");
  EXPECT_STREQ("Ben Wanderer", out);
  fmDisplayName(out, sizeof(out), "  J\xC3\xBCrgen   M\xC3\xBCller ");
  EXPECT_STREQ("J\xC3\xBCrgen M\xC3\xBCller", out);
}

TEST(FieldMeshUiText, EmojiOnlyNameFallsBackToKey) {
  const uint8_t key[4] = { 0xa3, 0xf0, 0x9c, 0x1e };
  char out[32];
  fmDisplayName(out, sizeof(out), "\xF0\x9F\x94\xA5\xF0\x9F\x94\xA5", key);
  EXPECT_STREQ("a3f09c1e", out);
  fmDisplayName(out, sizeof(out), "", nullptr);
  EXPECT_STREQ("", out);
}

TEST(FieldMeshUiText, DisplayNameNeverOverflows) {
  char out[8];
  fmDisplayName(out, sizeof(out), "\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4");
  EXPECT_LT(strlen(out), sizeof(out));
  // no half UTF-8 character at the end
  const char* p = out; while (*p) EXPECT_NE(0xFFFF, fmNextCodepoint(p));
}

TEST(FieldMeshUiText, FitAddsEllipsisOnlyWhenNeeded) {
  char out[40];
  EXPECT_STREQ("Anna", fmFit(out, sizeof(out), fmHelvR08, "Anna", 100));
  fmFit(out, sizeof(out), fmHelvR08, "Elisabeth-Charlotte", 40);
  EXPECT_LE(FmCanvas::textWidth(fmHelvR08, out), 40);
  EXPECT_NE(nullptr, strstr(out, "..."));
  // umlauts are cut as whole characters
  fmFit(out, sizeof(out), fmHelvR08, "\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C", 25);
  const char* p = out; while (*p) EXPECT_NE(0xFFFF, fmNextCodepoint(p));
}

TEST(FieldMeshUiText, WrapBreaksAtSpacesAndSplitsLongWords) {
  FmLine l[8];
  const char* s = "Wir sind am Parkplatz, Treffpunkt 12 Uhr?";
  int n = fmWrap(fmHelvR08, s, 60, l, 8);
  ASSERT_GT(n, 1);
  for (int i = 0; i < n; i++) {
    std::string line(s + l[i].start, l[i].len);
    EXPECT_LE(FmCanvas::textWidth(fmHelvR08, line.c_str()), 60) << line;
    EXPECT_NE(' ', line.front());
    EXPECT_NE(' ', line.back());
  }
  n = fmWrap(fmHelvR08, "Superkalifragilistischexpialigetisch", 40, l, 8);
  EXPECT_GT(n, 1);
}

TEST(FieldMeshUiText, AgesHopsDistances) {
  char b[24];
  EXPECT_STREQ("59s", fmAgeShort(b, sizeof(b), 59));
  EXPECT_STREQ("3m", fmAgeShort(b, sizeof(b), 180));
  EXPECT_STREQ("2h", fmAgeShort(b, sizeof(b), 7200));
  EXPECT_STREQ("5d", fmAgeShort(b, sizeof(b), 5 * 86400));
  EXPECT_STREQ("3 min ago", fmAgeLong(b, sizeof(b), 180));
  EXPECT_STREQ("1 day ago", fmAgeLong(b, sizeof(b), 86400));
  EXPECT_STREQ("5 days ago", fmAgeLong(b, sizeof(b), 5 * 86400));
  EXPECT_STREQ("99+", fmCount99(b, sizeof(b), 187));
  EXPECT_STREQ("direct", fmHops(b, sizeof(b), 0));
  EXPECT_STREQ("1 hop", fmHops(b, sizeof(b), 1));
  EXPECT_STREQ("3 hops", fmHops(b, sizeof(b), 3));
  EXPECT_STREQ("", fmHops(b, sizeof(b), -1));
  EXPECT_STREQ("115 m", fmDistance(b, sizeof(b), 115));
  EXPECT_STREQ("2.4 km", fmDistance(b, sizeof(b), 2400));
  EXPECT_STREQ("187 km", fmDistance(b, sizeof(b), 187000));
}

TEST(FieldMeshUiDraw, SnrBarsUseTheAgreedSteps) {
  EXPECT_EQ(4, fm::snrBars(5.0f));
  EXPECT_EQ(3, fm::snrBars(0.0f));
  EXPECT_EQ(2, fm::snrBars(-5.0f));
  EXPECT_EQ(1, fm::snrBars(-10.0f));
  EXPECT_EQ(0, fm::snrBars(-10.25f));
}

TEST(FieldMeshUiDraw, WarningTriangleIsSymmetric) {
  for (int s : { 8, 16, 18, 48, 56 }) {
    auto b = buf(64, 64);
    FmCanvas c(b.data(), 64, 64);
    fm::warnIcon(c, 0, 0, s);
    int W = (s % 2) ? s : s - 1;
    for (int y = 0; y < s; y++)
      for (int x = 0; x < W / 2; x++) EXPECT_EQ(c.get(x, y), c.get(W - 1 - x, y)) << "s=" << s;
  }
}

TEST(FieldMeshUiFrame, ContentAreaStaysInsideTheScreen) {
  for (int big = 0; big < 2; big++) {
    int W = big ? 200 : 128, H = big ? 200 : 64;
    auto b = buf(W, H);
    FmCanvas c(b.data(), W, H);
    FmFonts f = fmFonts(big);
    FmPageTab pages[7] = { { &fmIcon16_home }, { &fmIcon16_people }, { &fmIcon16_fm_marker }, { &fmIcon16_signal },
                           { &fmIcon16_target }, { &fmIcon16_rss }, { nullptr } };
    FmHint h[2] = { { FM_KEY_PRESS, "next" }, { FM_KEY_HOLD, "ok" } };
    FmStatus st = { 100, true, true, true, false, true, true, false, false, false };
    for (int sub = 0; sub < 2; sub++) {
      FmFrameSpec s = { "Großglockner Hüttenwirt Süd", sub == 1, pages, 7, 6, h, 2, st };
      FmArea a = fmDrawFrame(c, f, s);
      EXPECT_GE(a.x, 0); EXPECT_GT(a.y, 8); EXPECT_LE(a.x + a.w, W); EXPECT_LT(a.b, H); EXPECT_GT(a.b - a.y, 20);
    }
  }
}

TEST(FieldMeshUiFrame, OffGridInvertsTheHeader) {
  auto b = buf(128, 64);
  FmCanvas c(b.data(), 128, 64);
  FmFonts f = fmFonts(false);
  FmStatus st = { 50, false, false, false, false, false, true, false, false, false };
  FmFrameSpec s = { "Radio", false, nullptr, 0, 0, nullptr, 0, st };
  fmDrawFrame(c, f, s);
  int normal = countOn(c, 0, 0, 128, 9);
  s.st.offgrid = true;
  fmDrawFrame(c, f, s);
  EXPECT_GT(countOn(c, 0, 0, 128, 9), 128 * 9 / 2);
  EXPECT_LT(normal, 128 * 9 / 2);
}

TEST(FieldMeshUiPages, MessageScrollIsClamped) {
  auto b = buf(128, 64);
  FmCanvas c(b.data(), 128, 64);
  FmFonts f = fmFonts(false);
  FmArea a = { 0, 12, 128, 50 };
  FmMsgView m = { "Max", true, 60, 0, 1,
                  "Achtung: Weg ueber die Huette ist gesperrt (Steinschlag). Wir gehen ueber den Grat zurueck, Treffpunkt "
                  "Parkplatz Sued um 17:30. Bitte Stirnlampen mitnehmen, wird dunkel!" };
  int maxS = fmDrawMessage(c, f, a, m, 0);
  EXPECT_GT(maxS, 0);
  EXPECT_EQ(maxS, fmDrawMessage(c, f, a, m, 1000));   // no crash, same limit
  m.text = "ok";
  EXPECT_EQ(0, fmDrawMessage(c, f, a, m, 3));
}

TEST(FieldMeshUiPages, MenuScrollsToTheSelection) {
  auto b = buf(128, 64);
  FmCanvas c(b.data(), 128, 64);
  FmFonts f = fmFonts(false);
  FmArea a = { 0, 12, 128, 50 };
  FmMenuItem items[8];
  for (int i = 0; i < 8; i++) items[i] = { "Item", nullptr, nullptr, FM_MENU_PLAIN, 0, false };
  c.clear();
  fmDrawMenu(c, f, a, items, 8, 7);
  // the selected (last) row is drawn inverted somewhere inside the area
  EXPECT_GT(countOn(c, 0, a.y, 128, a.b - a.y), 100);
}
