// FieldMesh: tests for the GPS CLI filter (examples/companion_radio/GpsCli.h).
// GpsCycle owns the GPS, so upstream's periodic / one-shot commands are refused.

#include <gtest/gtest.h>

#include "../../examples/companion_radio/GpsCli.h"

TEST(FmGpsCli, RefusesCycleCommands) {
  EXPECT_TRUE(fmGpsCommandRefused("gps once"));
  EXPECT_TRUE(fmGpsCommandRefused("gps once -s"));
  EXPECT_TRUE(fmGpsCommandRefused("gps period"));
  EXPECT_TRUE(fmGpsCommandRefused("gps period 300"));
  EXPECT_TRUE(fmGpsCommandRefused("gps firstfix"));
  EXPECT_TRUE(fmGpsCommandRefused("gps firstfix 600"));
  EXPECT_TRUE(fmGpsCommandRefused("gps sync"));
}

TEST(FmGpsCli, KeepsReadingAndOnOff) {
  EXPECT_FALSE(fmGpsCommandRefused("gps"));
  EXPECT_FALSE(fmGpsCommandRefused("gps fix"));
  EXPECT_FALSE(fmGpsCommandRefused("gps fix_stats"));
  EXPECT_FALSE(fmGpsCommandRefused("gps diag"));
  EXPECT_FALSE(fmGpsCommandRefused("gps on"));
  EXPECT_FALSE(fmGpsCommandRefused("gps off"));
}

TEST(FmGpsCli, OnlyWholeWords) {
  EXPECT_FALSE(fmGpsCommandRefused("gps onceagain"));
  EXPECT_FALSE(fmGpsCommandRefused("gps periodic"));
  EXPECT_FALSE(fmGpsCommandRefused("set gps period 3"));
  EXPECT_FALSE(fmGpsCommandRefused(""));
}
