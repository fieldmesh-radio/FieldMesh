// FieldMesh: tests for the GPS CLI filter (examples/companion_radio/GpsCli.h).
// GpsCycle owns the GPS: "gps once" goes through it, upstream's periodic settings are refused.

#include <gtest/gtest.h>

#include "../../examples/companion_radio/GpsCli.h"

TEST(FmGpsCli, OnceGoesThroughGpsCycle) {
  EXPECT_EQ(FM_GPS_ONCE, fmGpsCommandKind("gps once"));
  EXPECT_EQ(FM_GPS_ONCE, fmGpsCommandKind("gps once -s"));
}

TEST(FmGpsCli, PeriodAndFirstFix) {
  EXPECT_EQ(FM_GPS_INFO, fmGpsCommandKind("gps period"));
  EXPECT_EQ(FM_GPS_INFO, fmGpsCommandKind("gps firstfix"));
  EXPECT_EQ(FM_GPS_INFO, fmGpsCommandKind("gps period  "));
  EXPECT_EQ(FM_GPS_REFUSED, fmGpsCommandKind("gps period 300"));
  EXPECT_EQ(FM_GPS_REFUSED, fmGpsCommandKind("gps period 5m"));
  EXPECT_EQ(FM_GPS_REFUSED, fmGpsCommandKind("gps firstfix 600"));
}

TEST(FmGpsCli, RestStaysUpstream) {
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps on"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps off"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps fix"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps fix_stats"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps diag"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps sync"));
}

TEST(FmGpsCli, OnlyWholeWords) {
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps onceagain"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("gps periodic"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind("set gps period 3"));
  EXPECT_EQ(FM_GPS_UPSTREAM, fmGpsCommandKind(""));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
