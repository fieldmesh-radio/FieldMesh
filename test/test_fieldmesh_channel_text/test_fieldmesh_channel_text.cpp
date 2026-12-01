// FieldMesh: tests for the channel message text rules (examples/companion_radio/ChannelText.h).
// The sender name decides the favourite check and what the history shows; the SOS channel
// rule decides whether an "!SOS" triggers the alarm (companion) or goes onto the board
// (FieldMesh repeater).

#include <gtest/gtest.h>

#include "../../examples/companion_radio/ChannelText.h"

namespace {

std::string sender(const char* text, int max_len = 33) {
  char out[64];
  strcpy(out, "untouched");
  if (!fmExtractSenderName(text, out, max_len)) return "<none>";
  return out;
}

}  // namespace

TEST(FieldMeshChannelText, SenderIsEverythingBeforeColonSpace) {
  EXPECT_EQ("Alex", sender("Alex: Hello"));
  EXPECT_EQ("Alex M1", sender("Alex M1: on my way"));
}

TEST(FieldMeshChannelText, PipeIsPartOfTheName) {
  EXPECT_EQ("Alice | Region", sender("Alice | Region: Hello"));
  EXPECT_EQ("A | B | C", sender("A | B | C: x"));
}

TEST(FieldMeshChannelText, FirstColonSpaceWins) {
  // the message itself may contain ": "
  EXPECT_EQ("Alex", sender("Alex: Time: 12:30"));
  EXPECT_EQ("Alex", sender("Alex: !SOS 48.7758,9.1829 bat78%"));
}

TEST(FieldMeshChannelText, ColonWithoutSpaceIsNotASeparator) {
  EXPECT_EQ("Node", sender("Node: 12:30 meet at 10:00"));
  EXPECT_EQ("<none>", sender("12:30 no sender"));
}

TEST(FieldMeshChannelText, NoSenderRecognised) {
  EXPECT_EQ("<none>", sender("plain text without separator"));
  EXPECT_EQ("<none>", sender(": empty name"));
  EXPECT_EQ("<none>", sender(""));
  EXPECT_EQ("<none>", sender(NULL));
}

TEST(FieldMeshChannelText, NameMustFitIncludingTerminator) {
  // node names are at most 31 characters, buffers are 32/33 bytes
  const char* text31 = "abcdefghijklmnopqrstuvwxyz01234: hi";   // 31-char name
  EXPECT_EQ("abcdefghijklmnopqrstuvwxyz01234", sender(text31, 32));
  EXPECT_EQ("<none>", sender(text31, 31));   // no truncation - better no name than a wrong one
}

TEST(FieldMeshChannelText, OutputUntouchedWhenNotRecognised) {
  char out[16] = "keep";
  EXPECT_FALSE(fmExtractSenderName("no separator", out, sizeof(out)));
  EXPECT_STREQ("keep", out);
}

TEST(FieldMeshChannelText, SosChannelNames) {
  const char* sos[] = { "SOS", "sos", "#sos", "#SOS", "TeamSOS", "sos-alpine", "Sos" };
  for (const char* n : sos) EXPECT_TRUE(fmIsSosChannelName(n)) << n;
}

TEST(FieldMeshChannelText, NonSosChannelNames) {
  const char* other[] = { "Public", "#test", "so s", "SO", "", "s0s", "Team" };
  for (const char* n : other) EXPECT_FALSE(fmIsSosChannelName(n)) << n;
  EXPECT_FALSE(fmIsSosChannelName(NULL));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(FieldMeshSosText, ParsesNamePositionAndBattery) {
  FmSosInfo s;
  ASSERT_TRUE(fmParseSosText("Chris: !SOS 48.6935,9.0147 bat64%", s));
  EXPECT_STREQ("Chris", s.name);
  EXPECT_TRUE(s.hasPos);
  EXPECT_NEAR(48.6935, s.lat, 1e-6);
  EXPECT_NEAR(9.0147, s.lon, 1e-6);
  EXPECT_EQ(64, s.batt);
}

TEST(FieldMeshSosText, WithoutGpsOrBattery) {
  FmSosInfo s;
  ASSERT_TRUE(fmParseSosText("Alice | Region: !SOS no GPS", s));
  EXPECT_STREQ("Alice | Region", s.name);
  EXPECT_FALSE(s.hasPos);
  EXPECT_EQ(-1, s.batt);
  ASSERT_TRUE(fmParseSosText("Bob: !SOS no GPS bat5%", s));
  EXPECT_EQ(5, s.batt);
}

TEST(FieldMeshSosText, NegativeCoordinatesAndOddInput) {
  FmSosInfo s;
  ASSERT_TRUE(fmParseSosText("x: !SOS -33.8679,-151.2073 bat100%", s));
  EXPECT_TRUE(s.hasPos);
  EXPECT_NEAR(-151.2073, s.lon, 1e-6);
  EXPECT_EQ(100, s.batt);
  ASSERT_TRUE(fmParseSosText("!SOS 123.0,9.0", s));      // latitude out of range, no name
  EXPECT_FALSE(s.hasPos);
  EXPECT_STREQ("", s.name);
  ASSERT_TRUE(fmParseSosText("Eve: !SOS 48.1,9.2 bat999%", s));
  EXPECT_EQ(-1, s.batt);
  EXPECT_FALSE(fmParseSosText("Eve: hello", s));
  EXPECT_FALSE(fmParseSosText(NULL, s));
}
