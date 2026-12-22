// FieldMesh 2.5: light button presets and the values offered by the settings menu
// (examples/companion_radio/SideButton.h).

#include <gtest/gtest.h>
#include <string>

#include "../../examples/companion_radio/SideButton.h"

TEST(SideButton, DefaultPresetIsUpstreamBehaviour) {
  // preset 0 must stay "any press = light" so that nothing changes for existing users
  EXPECT_EQ(FM_SIDE_LIGHT, fmSidePreset(0).press);
  EXPECT_EQ(FM_SIDE_LIGHT, fmSidePreset(0).hold);
  EXPECT_TRUE(fmSidePresetLightsOnPress(0));
}

TEST(SideButton, PresetsInStoredOrder) {
  // the stored value is the index: these must never move
  ASSERT_EQ(4, FM_SIDE_PRESET_COUNT);
  EXPECT_EQ(FM_SIDE_LIGHT, fmSidePreset(1).press);
  EXPECT_EQ(FM_SIDE_STEADY, fmSidePreset(1).hold);
  EXPECT_EQ(FM_SIDE_BACK, fmSidePreset(2).press);
  EXPECT_EQ(FM_SIDE_STEADY, fmSidePreset(2).hold);
  EXPECT_EQ(FM_SIDE_STEADY, fmSidePreset(3).press);
  EXPECT_EQ(FM_SIDE_STEADY, fmSidePreset(3).hold);
  EXPECT_FALSE(fmSidePresetLightsOnPress(2));
  EXPECT_FALSE(fmSidePresetLightsOnPress(3));
}

TEST(SideButton, UnknownPresetFallsBackToDefault) {
  EXPECT_EQ(&FM_SIDE_PRESETS[0], &fmSidePreset(FM_SIDE_PRESET_COUNT));
  EXPECT_EQ(&FM_SIDE_PRESETS[0], &fmSidePreset(255));
}

TEST(SideButton, NextPresetWrapsAround) {
  EXPECT_EQ(1, fmNextSidePreset(0));
  EXPECT_EQ(0, fmNextSidePreset(FM_SIDE_PRESET_COUNT - 1));
}

TEST(SideButton, HoldTimeCyclesAndRejectsUnknownValues) {
  EXPECT_EQ(1000, fmSideHoldMs(1000));
  EXPECT_EQ(500, fmSideHoldMs(500));
  EXPECT_EQ(FM_SIDE_HOLD_DEFAULT, fmSideHoldMs(0));
  EXPECT_EQ(FM_SIDE_HOLD_DEFAULT, fmSideHoldMs(123));
  EXPECT_EQ(750, fmNextSideHoldMs(500));
  EXPECT_EQ(1500, fmNextSideHoldMs(1000));
  EXPECT_EQ(500, fmNextSideHoldMs(1500));
  EXPECT_EQ(500, fmNextSideHoldMs(123));
}

TEST(SideButton, HoldTimeText) {
  char b[12];
  fmFormatSideHold(b, sizeof(b), 500);  EXPECT_EQ(std::string("0.5 s"), b);
  fmFormatSideHold(b, sizeof(b), 750);  EXPECT_EQ(std::string("0.75 s"), b);
  fmFormatSideHold(b, sizeof(b), 1000); EXPECT_EQ(std::string("1 s"), b);
  fmFormatSideHold(b, sizeof(b), 1500); EXPECT_EQ(std::string("1.5 s"), b);
}

TEST(SideButton, LightDelayCyclesFromAnyValue) {
  EXPECT_EQ(3, fmNextLightDelay(0));
  EXPECT_EQ(10, fmNextLightDelay(5));
  EXPECT_EQ(0, fmNextLightDelay(30));
  // -1 (always on) and -2 (always off) come from the CLI only: the menu starts the list again
  EXPECT_EQ(0, fmNextLightDelay(-1));
  EXPECT_EQ(0, fmNextLightDelay(-2));
  EXPECT_EQ(0, fmNextLightDelay(7));
}

TEST(SideButton, LightDelayText) {
  char b[12];
  fmFormatLightDelay(b, sizeof(b), 0);  EXPECT_EQ(std::string("0 s"), b);
  fmFormatLightDelay(b, sizeof(b), 30); EXPECT_EQ(std::string("30 s"), b);
  fmFormatLightDelay(b, sizeof(b), -1); EXPECT_EQ(std::string("on"), b);
  fmFormatLightDelay(b, sizeof(b), -2); EXPECT_EQ(std::string("off"), b);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
