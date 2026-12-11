// FieldMesh: tests for the new UI frame buffer, fonts and icons (src/helpers/ui/fieldmesh).
// The bit order was the source of real trouble in V4.x (icons bit-mirrored for an old GxEPD driver).
// These tests pin the one format used everywhere: rows top to bottom, ceil(w/8) bytes, MSB = left pixel.

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "helpers/ui/fieldmesh/FmCanvas.h"
#include "helpers/ui/fieldmesh/FmFontData.h"
#include "helpers/ui/fieldmesh/FmIconData.h"
#include "helpers/ui/fieldmesh/FmTestPattern.h"

namespace {

std::vector<uint8_t> buf(int w, int h) { return std::vector<uint8_t>(FmCanvas::bufferSize(w, h), 0); }

// same art as fm-test-arrow in tools/fm-ui/gen_fm_ui.py
const char* ARROW[16] = {
  "##..............", "###.......#.....", ".##.......##....", "..........###...",
  "###############.", "################", "###############.", "..........###...",
  "..........##....", "..........#.....", "................", "#...............",
  "##..............", "###.............", "####............", "#####...........",
};

}  // namespace

TEST(FieldMeshUiCanvas, PixelZeroIsTheHighBitOfTheFirstByte) {
  auto b = buf(16, 2);
  FmCanvas c(b.data(), 16, 2);
  c.px(0, 0);
  EXPECT_EQ(0x80, b[0]);
  c.px(9, 0);
  EXPECT_EQ(0x40, b[1]);    // x = 9 -> second byte, second bit from the left
  c.px(15, 1);
  EXPECT_EQ(0x01, b[3]);    // row 1 starts at byte 2 (stride 2)
}

TEST(FieldMeshUiCanvas, StrideRoundsUpForOddWidths) {
  EXPECT_EQ(2 * 3, FmCanvas::bufferSize(9, 3));
  EXPECT_EQ(25 * 200, FmCanvas::bufferSize(200, 200));   // M1: 5000 bytes
  EXPECT_EQ(16 * 64, FmCanvas::bufferSize(128, 64));     // OLED: 1024 bytes
}

TEST(FieldMeshUiCanvas, OutOfRangePixelsAreIgnored) {
  auto b = buf(8, 1);
  FmCanvas c(b.data(), 8, 1);
  c.px(-1, 0); c.px(8, 0); c.px(0, 1); c.px(0, -1);
  EXPECT_EQ(0, b[0]);
  EXPECT_FALSE(c.get(8, 0));
}

TEST(FieldMeshUiIcons, GeneratedArrowMatchesItsArtPixelForPixel) {
  const FmIcon& ic = fmIcon16_fm_test_arrow;
  ASSERT_EQ(16, ic.w);
  ASSERT_EQ(16, ic.h);
  auto b = buf(16, 16);
  FmCanvas c(b.data(), 16, 16);
  c.icon(0, 0, ic);
  for (int y = 0; y < 16; y++)
    for (int x = 0; x < 16; x++)
      EXPECT_EQ(ARROW[y][x] == '#', c.get(x, y)) << "x=" << x << " y=" << y;
}

TEST(FieldMeshUiIcons, ArrowBytesAreNotMirrored) {
  // row 5 is "################" (0xFF 0xFF), row 0 "##.............." must be 0xC0 0x00 (not 0x03 / 0x00 0xC0)
  EXPECT_EQ(0xC0, fmIcon16_fm_test_arrow.bits[0]);
  EXPECT_EQ(0x00, fmIcon16_fm_test_arrow.bits[1]);
  EXPECT_EQ(0xE0, fmIcon16_fm_test_arrow.bits[2]);   // "###......."
  EXPECT_EQ(0x20, fmIcon16_fm_test_arrow.bits[3]);   // "..#....." second byte
}

TEST(FieldMeshUiIcons, OpenIconicIconsHaveTheirNominalSize) {
  EXPECT_EQ(8, fmIcon8_home.w);  EXPECT_EQ(8, fmIcon8_home.h);
  EXPECT_EQ(16, fmIcon16_home.w); EXPECT_EQ(16, fmIcon16_home.h);
  EXPECT_EQ(16, fmIcon16_fm_marker.w);
}

TEST(FieldMeshUiFonts, CapitalFHasItsBarsOnTheRight) {
  auto b = buf(40, 40);
  FmCanvas c(b.data(), 40, 40);
  int x2 = c.text(fmHelvB12, 2, 2, "F");
  EXPECT_EQ(2 + fmHelvB12.glyph('F')->advance, x2);
  // find the stem (leftmost column with pixels) and the top row
  int left = 99, top = 99, right = -1;
  for (int y = 0; y < 40; y++)
    for (int x = 0; x < 40; x++)
      if (c.get(x, y)) { if (x < left) left = x; if (y < top) top = y; if (x > right) right = x; }
  ASSERT_LT(left, right);
  int bottom = -1;
  for (int y = 0; y < 40; y++) if (c.get(left, y)) bottom = y;
  EXPECT_TRUE(c.get(right, top));      // top bar reaches the right end
  EXPECT_FALSE(c.get(right, bottom));  // the foot of an F has no bar (an "L" or a mirrored glyph would)
}

TEST(FieldMeshUiFonts, Utf8UmlautsMapToLatin1Glyphs) {
  const FmGlyph* a = fmHelvR08.glyph(0xC4);   // Ä
  const FmGlyph* q = fmHelvR08.glyph('?');
  EXPECT_NE(a, q);
  EXPECT_EQ(FmCanvas::textWidth(fmHelvR08, "\xC3\x84"), a->advance);
}

TEST(FieldMeshUiFonts, EmojiAndBrokenUtf8AreLeftOut) {
  // "A" + U+1F525 (fire) + "B": the emoji takes no space
  const char* s = "A\xF0\x9F\x94\xA5" "B";
  EXPECT_EQ(FmCanvas::textWidth(fmHelvR08, "AB"), FmCanvas::textWidth(fmHelvR08, s));
  // truncated sequence does not swallow the next character
  EXPECT_EQ(FmCanvas::textWidth(fmHelvR08, "B"), FmCanvas::textWidth(fmHelvR08, "\xC3" "B"));
}

TEST(FieldMeshUiFonts, LargeFontKeepsDigitsButDropsUmlauts) {
  EXPECT_NE(fmHelvB24.glyph('7'), fmHelvB24.glyph('?'));
  EXPECT_EQ(fmHelvB24.glyph(0xC4), fmHelvB24.glyph('?'));   // not needed on the large font
}

TEST(FieldMeshUiTestPattern, FrameAndCornerDigitsAreInPlace) {
  for (int size : {64, 200}) {
    int w = size == 64 ? 128 : 200, h = size;
    auto b = buf(w, h);
    FmCanvas c(b.data(), w, h);
    fmDrawTestPattern(c);
    // frame on all four edges
    for (int x = 0; x < w; x++) { EXPECT_TRUE(c.get(x, 0)); EXPECT_TRUE(c.get(x, h - 1)); }
    for (int y = 0; y < h; y++) { EXPECT_TRUE(c.get(0, y)); EXPECT_TRUE(c.get(w - 1, y)); }
    // something drawn inside each corner (digits), nothing on the frame's inner neighbour row
    auto any = [&](int x0, int y0) { for (int y = y0; y < y0 + 14; y++) for (int x = x0; x < x0 + 10; x++) if (c.get(x, y)) return true; return false; };
    EXPECT_TRUE(any(2, 2));
    EXPECT_TRUE(any(w - 12, 2));
    EXPECT_TRUE(any(w - 12, h - 16));
    EXPECT_TRUE(any(2, h - 16));
  }
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
