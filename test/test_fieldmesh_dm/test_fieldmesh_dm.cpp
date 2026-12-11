// FieldMesh: retries of direct messages written on the device (examples/companion_radio/DmRetry.h)
#include <gtest/gtest.h>
#include "../../examples/companion_radio/DmRetry.h"

namespace {
// drives the state machine like the UI: returns the sequence of actions until it ends
struct Sim {
  FmDmRetry r;
  uint32_t now = 1000;
  int sends = 0, resets = 0;
  bool floodAfterReset = false;
  bool pathKnown;
  explicit Sim(bool path) : pathKnown(path) { r.start(path, now); }
  // one attempt; returns the action that happened
  FmDmRetry::Action step(bool offgrid = false) {
    FmDmRetry::Action a = r.poll(now);
    if (a == FmDmRetry::RESET_PATH_AND_SEND) { resets++; pathKnown = false; }
    if (a == FmDmRetry::SEND || a == FmDmRetry::RESET_PATH_AND_SEND) {
      sends++;
      r.sent(0x1000 + r.nextAttempt(), 5000, !pathKnown, offgrid, now);
    }
    return a;
  }
};
}  // namespace

TEST(FieldMeshDmRetry, KnownPathFourDirectThenOneFlood) {
  Sim s(true);
  for (int i = 0; i < 4; i++) {
    EXPECT_EQ(FmDmRetry::SEND, s.step());
    EXPECT_FALSE(s.r.lastFlood);
    EXPECT_EQ(FmDmRetry::NONE, s.r.poll(s.now + 5000));   // still waiting for the ACK
    s.now += 6000;
  }
  EXPECT_EQ(FmDmRetry::RESET_PATH_AND_SEND, s.step());
  EXPECT_TRUE(s.r.lastFlood);
  s.now += 6000;
  EXPECT_EQ(FmDmRetry::FAILED_NOW, s.r.poll(s.now));
  EXPECT_EQ(FmDmRetry::FAILED, s.r.state);
  EXPECT_EQ(5, s.sends);
  EXPECT_EQ(1, s.resets);
  EXPECT_EQ(FmDmRetry::NONE, s.r.poll(s.now + 100000));   // ended: nothing more
}

TEST(FieldMeshDmRetry, UnknownPathThreeFloods) {
  Sim s(false);
  for (int i = 0; i < 3; i++) { EXPECT_EQ(FmDmRetry::SEND, s.step()); s.now += 6000; }
  EXPECT_EQ(FmDmRetry::FAILED_NOW, s.r.poll(s.now));
  EXPECT_EQ(3, s.sends);
  EXPECT_EQ(0, s.resets);
}

TEST(FieldMeshDmRetry, AttemptCounterCountsUp) {
  FmDmRetry r;
  r.start(true, 0);
  for (uint8_t i = 0; i < 5; i++) {
    EXPECT_EQ(i, r.nextAttempt());
    ASSERT_NE(FmDmRetry::NONE, r.poll(i * 10000u));
    r.sent(100 + i, 1000, false, false, i * 10000u);
  }
}

TEST(FieldMeshDmRetry, AckOfAnyAttemptDelivers) {
  Sim s(true);
  s.step(); s.now += 6000;
  s.step();                                 // attempt 2 on air
  EXPECT_FALSE(s.r.onAck(0x9999));          // someone else's ACK
  EXPECT_TRUE(s.r.onAck(0x1000));           // late ACK of attempt 1
  EXPECT_EQ(FmDmRetry::DELIVERED, s.r.state);
  EXPECT_FALSE(s.r.onAck(0x1001));          // only once
  EXPECT_EQ(FmDmRetry::NONE, s.r.poll(s.now + 100000));
}

TEST(FieldMeshDmRetry, NoAckBeforeTheFirstSend) {
  FmDmRetry r;
  r.start(false, 0);
  EXPECT_FALSE(r.onAck(0));
  EXPECT_FALSE(r.onAck(123));
}

TEST(FieldMeshDmRetry, OffGridWaitsLonger) {
  FmDmRetry a, b;
  a.start(false, 0); b.start(false, 0);
  a.poll(0); a.sent(1, 24000, true, false, 0);
  b.poll(0); b.sent(1, 24000, true, true, 0);
  EXPECT_EQ(FmDmRetry::SEND, a.poll(25000 + FM_DM_MARGIN_MS));
  EXPECT_EQ(FmDmRetry::NONE, b.poll(25000 + FM_DM_MARGIN_MS));
  EXPECT_EQ(FmDmRetry::SEND, b.poll(24000 + FM_DM_MARGIN_MS + FM_DM_OFFGRID_EXTRA_MS));
}

TEST(FieldMeshDmRetry, FailedSendCountsAndRetriesSoon) {
  FmDmRetry r;
  r.start(false, 0);
  ASSERT_EQ(FmDmRetry::SEND, r.poll(0));
  r.sendFailed(0);
  EXPECT_EQ(FmDmRetry::NONE, r.poll(FM_DM_RETRY_FAILED_MS - 1));
  EXPECT_EQ(FmDmRetry::SEND, r.poll(FM_DM_RETRY_FAILED_MS));
  EXPECT_EQ(1, r.attempts);
}

TEST(FieldMeshDmRetry, MillisWrapAround) {
  FmDmRetry r;
  uint32_t t = 0xFFFFF000u;
  r.start(false, t);
  ASSERT_EQ(FmDmRetry::SEND, r.poll(t));
  r.sent(1, 5000, true, false, t);
  EXPECT_EQ(FmDmRetry::NONE, r.poll(t + 3000));          // wrapped, still waiting
  EXPECT_EQ(FmDmRetry::SEND, r.poll(t + 7000));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
