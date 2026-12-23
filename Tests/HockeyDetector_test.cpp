// Host tests for HockeyDetector, driven by synthetic 100 Hz IMU data.
//
// The signals are simplified models of what the wrist sees:
//   bench    - gravity plus a little noise, almost no rotation
//   skating  - arm swing: accelerations of a few m/s^2 and ~150 deg/s rotation
//   faceoff  - standing still on the ice
//   fall     - free fall, a hard impact, then lying with the wrist turned
//   hit      - a hard impact while skating, skating on straight after
//   shot     - a very fast wrist swing, then the stick impact
// They are not real recordings: real data from the watch will refine the
// thresholds, and these tests guard the logic around them.

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "HockeyDetector.hpp"

namespace
{

constexpr float kPi = 3.14159265f;
constexpr float kG  = HockeyDetector::kG;

class Recorder : public HockeyDetector::IListener
{
public:
    std::vector<HockeyDetector::ShiftInfo>  shifts;
    std::vector<HockeyDetector::ImpactInfo> impacts;
    void onShiftEnd(const HockeyDetector::ShiftInfo& s) override { shifts.push_back(s); }
    void onImpact(const HockeyDetector::ImpactInfo& i) override { impacts.push_back(i); }
};

/// Generates samples at 100 Hz and feeds them to a detector.
class Rink
{
public:
    explicit Rink(HockeyDetector& d) : mDet(d) {}

    uint32_t nowMs() const { return mT; }

    void bench(float seconds)
    {
        forSamples(seconds, [this](float) {
            feed(noise(0.15f), 3.0f + noise(0.15f), 9.3f + noise(0.15f),
                 noise(4.0f), noise(4.0f), noise(4.0f));
        });
        hrToward(110, seconds, -1.0f);
    }

    void faceoff(float seconds) { bench(seconds); }

    void skate(float seconds)
    {
        forSamples(seconds, [this](float t) {
            const float w = 2.0f * kPi * 1.4f * t;   // ~1.4 strides per second
            feed(4.0f * std::sin(w) + noise(0.3f),
                 3.0f + 2.0f * std::cos(w) + noise(0.3f),
                 9.3f + 3.0f * std::sin(2.0f * w) + noise(0.3f),
                 150.0f * std::sin(w) + noise(10.0f),
                 80.0f * std::cos(w) + noise(10.0f),
                 40.0f * std::sin(2.0f * w) + noise(10.0f));
        });
        hrToward(175, seconds, 1.5f);
    }

    void fall()
    {
        // 150 ms free fall
        forSamples(0.15f, [this](float) { feed(0.5f, 0.3f, 0.8f, 200.0f, 50.0f, 30.0f); });
        // 30 ms impact at ~8 g
        forSamples(0.03f, [this](float) { feed(30.0f, 15.0f, 70.0f, 300.0f, 100.0f, 50.0f); });
        // 2 s lying on the ice, wrist turned onto its side (gravity on X)
        forSamples(2.0f, [this](float) {
            feed(9.6f + noise(0.2f), 0.5f + noise(0.2f), 1.0f + noise(0.2f),
                 noise(5.0f), noise(5.0f), noise(5.0f));
        });
    }

    void hit()
    {
        // ~9 g: a real collision
        forSamples(0.04f, [this](float) { feed(65.0f, 38.0f, 45.0f, 200.0f, 120.0f, 60.0f); });
    }

    void bump()
    {
        // ~4.8 g: a hard stop or a nudge, which is not a hit
        forSamples(0.04f, [this](float) { feed(35.0f, 20.0f, 25.0f, 200.0f, 120.0f, 60.0f); });
    }

    void glideAfterBump()
    {
        // A bump, then coasting: quiet for 1.5 s with the wrist barely turned.
        bump();
        forSamples(1.5f, [this](float) {
            feed(noise(0.2f), 3.0f + noise(0.2f), 9.3f + noise(0.2f),
                 noise(5.0f), noise(5.0f), noise(5.0f));
        });
    }

    /// A fall with no free fall at the wrist: impact, hand turned onto the ice.
    void fallNoFreeFall() { turnAfter(25.0f, 10.0f, 70.0f); }   // ~7.6 g

    /// Sitting down on the bench: a light jolt, wrist turned and still.
    void sitDown() { turnAfter(20.0f, 10.0f, 30.0f); }           // ~3.8 g

    void turnAfter(float ax, float ay, float az)
    {
        forSamples(0.03f, [this, ax, ay, az](float) { feed(ax, ay, az, 300.0f, 100.0f, 50.0f); });
        forSamples(2.0f, [this](float) {
            feed(9.6f + noise(0.2f), 0.5f + noise(0.2f), 1.0f + noise(0.2f),
                 noise(5.0f), noise(5.0f), noise(5.0f));
        });
    }

    void shot()
    {
        // Wind-up and swing: very fast rotation, then the puck/stick impact.
        forSamples(0.25f, [this](float) { feed(8.0f, 6.0f, 9.0f, 1200.0f, 300.0f, 200.0f); });
        forSamples(0.03f, [this](float) { feed(30.0f, 20.0f, 20.0f, 900.0f, 200.0f, 100.0f); });
    }

    void stickBang()
    {
        forSamples(0.03f, [this](float) { feed(30.0f, 15.0f, 20.0f, 100.0f, 50.0f, 20.0f); });
    }

private:
    template <typename F>
    void forSamples(float seconds, F f)
    {
        const int n = static_cast<int>(seconds * 100.0f + 0.5f);
        for (int i = 0; i < n; ++i) {
            f(static_cast<float>(i) / 100.0f);
            mT += 10;
        }
    }

    void feed(float ax, float ay, float az, float gx, float gy, float gz)
    {
        mDet.addSample(ax, ay, az, gx, gy, gz, mT);
        if (mT % 1000 == 0) { mDet.addHeartRate(static_cast<uint8_t>(mHr), mT); }
    }

    /// Heart rate moves toward @p target by @p perSec bpm per second. It is
    /// applied after the segment, so it only matters across segments; good
    /// enough for the recovery test, which uses its own HR feed.
    void hrToward(float target, float seconds, float perSec)
    {
        mHr += perSec * seconds;
        if ((perSec > 0 && mHr > target) || (perSec < 0 && mHr < target)) { mHr = target; }
    }

    float noise(float amp)
    {
        mSeed = mSeed * 1664525u + 1013904223u;
        const float u = static_cast<float>(mSeed >> 8) / static_cast<float>(1u << 24); // 0..1
        return (u * 2.0f - 1.0f) * amp;
    }

    HockeyDetector& mDet;
    uint32_t mT    = 1000;
    uint32_t mSeed = 12345u;
    float    mHr   = 100.0f;
};

struct HockeyDetectorTest : public ::testing::Test {
    HockeyDetector det;
    Recorder       rec;
    Rink           rink{det};
    void SetUp() override { det.setListener(&rec); }
};

} // namespace

TEST_F(HockeyDetectorTest, BenchOnlyIsNotAShift)
{
    rink.bench(120);
    EXPECT_FALSE(det.getStats().onIce);
    EXPECT_EQ(det.getStats().shiftCount, 0);
    EXPECT_EQ(det.getStats().iceTimeSec, 0u);
}

TEST_F(HockeyDetectorTest, CountsShiftsAndTheirLength)
{
    rink.bench(30);
    rink.skate(45);
    rink.bench(90);
    rink.skate(40);
    rink.bench(60);

    const auto& s = det.getStats();
    EXPECT_FALSE(s.onIce);
    ASSERT_EQ(s.shiftCount, 2);
    ASSERT_EQ(rec.shifts.size(), 2u);
    EXPECT_NEAR(rec.shifts[0].durationSec, 45, 3);
    EXPECT_NEAR(rec.shifts[1].durationSec, 40, 3);
    EXPECT_NEAR(s.iceTimeSec, 85u, 5);
    EXPECT_NEAR(s.longestShiftSec, 45, 3);
    EXPECT_NEAR(det.averageShiftSec(), 42, 3);
}

TEST_F(HockeyDetectorTest, FaceoffDoesNotSplitAShift)
{
    rink.bench(30);
    rink.skate(20);
    rink.faceoff(15);   // standing for the faceoff
    rink.skate(25);
    rink.bench(60);

    ASSERT_EQ(det.getStats().shiftCount, 1);
    EXPECT_NEAR(rec.shifts[0].durationSec, 60, 3);
}

TEST_F(HockeyDetectorTest, ShiftIsLiveWhileOnIce)
{
    rink.bench(20);
    rink.skate(30);
    EXPECT_TRUE(det.getStats().onIce);
    EXPECT_NEAR(det.currentStateSec(rink.nowMs()), 30u, 3);
    EXPECT_NEAR(det.iceTimeSec(rink.nowMs()), 30u, 3);
    EXPECT_EQ(det.getStats().shiftCount, 0);   // counted when it ends
}

TEST_F(HockeyDetectorTest, ShortBurstIsDropped)
{
    rink.bench(30);
    rink.skate(9);
    rink.bench(60);
    EXPECT_EQ(det.getStats().shiftCount, 0);
    EXPECT_EQ(det.getStats().iceTimeSec, 0u);
}

TEST_F(HockeyDetectorTest, PauseClosesTheShift)
{
    rink.bench(20);
    rink.skate(40);
    det.pause(rink.nowMs());
    EXPECT_FALSE(det.getStats().onIce);
    ASSERT_EQ(det.getStats().shiftCount, 1);
    EXPECT_NEAR(rec.shifts[0].durationSec, 40, 3);
}

TEST_F(HockeyDetectorTest, DetectsAFall)
{
    rink.bench(20);
    rink.skate(50);
    rink.fall();
    rink.skate(50);
    rink.bench(40);   // the shift ends: its impacts settle

    const auto& s = det.getStats();
    EXPECT_EQ(s.falls, 1);
    EXPECT_EQ(s.hits, 0);
    ASSERT_EQ(rec.impacts.size(), 1u);
    EXPECT_EQ(rec.impacts[0].kind, HockeyDetector::ImpactKind::FALL);
    EXPECT_GT(rec.impacts[0].peakG, 5.0f);
}

TEST_F(HockeyDetectorTest, DetectsAHit)
{
    rink.bench(20);
    rink.skate(50);
    rink.hit();
    rink.skate(50);
    rink.bench(40);   // the shift ends: its impacts settle

    const auto& s = det.getStats();
    EXPECT_EQ(s.hits, 1);
    EXPECT_EQ(s.falls, 0);
    ASSERT_EQ(rec.impacts.size(), 1u);
    EXPECT_EQ(rec.impacts[0].kind, HockeyDetector::ImpactKind::HIT);
}

TEST_F(HockeyDetectorTest, ShotIsNotAHit)
{
    rink.bench(20);
    rink.skate(50);
    rink.shot();
    rink.skate(50);
    rink.bench(40);   // the shift ends: its impacts settle

    EXPECT_EQ(det.getStats().hits, 0);
    EXPECT_EQ(det.getStats().falls, 0);
    ASSERT_EQ(rec.impacts.size(), 1u);
    EXPECT_EQ(rec.impacts[0].kind, HockeyDetector::ImpactKind::STICK);
    EXPECT_EQ(det.getStats().shots, 1);
}

TEST_F(HockeyDetectorTest, ShotsOnTheBenchDontCount)
{
    rink.bench(60);
    rink.shot();             // swinging the stick on the bench
    rink.bench(80);
    EXPECT_EQ(det.getStats().shots, 0);
}

TEST_F(HockeyDetectorTest, StickOnTheBoardsFromTheBenchIsIgnored)
{
    rink.bench(60);
    rink.stickBang();
    rink.hit();          // even a hard one
    rink.bench(80);      // long enough to settle

    EXPECT_EQ(det.getStats().hits, 0);
    EXPECT_EQ(det.getStats().falls, 0);
    ASSERT_EQ(rec.impacts.size(), 1u);   // one spike: the two are back to back
    EXPECT_EQ(rec.impacts[0].where, HockeyDetector::ImpactWhere::BENCH);
}

TEST_F(HockeyDetectorTest, ClimbingOntoTheBenchIsNotAFallOrHit)
{
    rink.bench(20);
    rink.skate(40);
    rink.hit();              // swinging a leg over the boards
    rink.skate(3.5f);
    rink.sitDown();          // dropping onto the bench, wrist turned, still
    rink.bench(40);

    EXPECT_EQ(det.getStats().shiftCount, 1);
    EXPECT_EQ(det.getStats().hits, 0);
    EXPECT_EQ(det.getStats().falls, 0);
    ASSERT_EQ(rec.impacts.size(), 2u);
    EXPECT_NE(rec.impacts[0].where, HockeyDetector::ImpactWhere::ICE);
    EXPECT_NE(rec.impacts[1].where, HockeyDetector::ImpactWhere::ICE);
}

TEST_F(HockeyDetectorTest, BoardsClimbsSecondsFromTheShiftEdgesAreNotHits)
{
    // Game 3: the watch's shift edges sit 20-35 s from the real climbs.
    rink.bench(30);
    rink.skate(20);
    rink.hit();              // over the boards, 20 s into the detected shift
    rink.skate(60);
    rink.hit();              // a real collision mid-shift
    rink.skate(60);
    rink.hit();              // back over the boards, 30 s before the detected end
    rink.skate(30);
    rink.bench(40);

    EXPECT_EQ(det.getStats().shiftCount, 1);
    EXPECT_EQ(det.getStats().hits, 1);
    ASSERT_EQ(rec.impacts.size(), 3u);
    EXPECT_EQ(rec.impacts[0].where, HockeyDetector::ImpactWhere::EDGE);
    EXPECT_EQ(rec.impacts[1].where, HockeyDetector::ImpactWhere::ICE);
    EXPECT_EQ(rec.impacts[2].where, HockeyDetector::ImpactWhere::EDGE);
}

TEST_F(HockeyDetectorTest, SteppingOntoTheIceIsNotAHit)
{
    rink.bench(30);
    rink.hit();              // over the boards
    rink.skate(40);
    rink.bench(40);

    EXPECT_EQ(det.getStats().shiftCount, 1);
    EXPECT_EQ(det.getStats().hits, 0);
}

TEST_F(HockeyDetectorTest, MidShiftHitShowsUpWhileStillSkating)
{
    rink.bench(20);
    rink.skate(50);
    rink.hit();
    rink.skate(30);
    EXPECT_EQ(det.getStats().hits, 0);   // not settled yet
    rink.skate(60);
    EXPECT_EQ(det.getStats().hits, 1);   // settled, shift still going
    EXPECT_TRUE(det.getStats().onIce);
}

TEST_F(HockeyDetectorTest, FidgetingOnTheBenchDoesNotStretchAShift)
{
    rink.bench(30);
    rink.skate(40);
    rink.bench(8);
    rink.skate(2);           // grabbing a water bottle
    rink.bench(40);

    ASSERT_EQ(rec.shifts.size(), 1u);
    EXPECT_NEAR(rec.shifts[0].durationSec, 40, 3);
}

TEST_F(HockeyDetectorTest, SeveralEventsInOneGame)
{
    rink.bench(30);
    rink.skate(50); rink.hit(); rink.skate(50); rink.shot(); rink.skate(50);
    rink.bench(90);
    rink.skate(50); rink.fall(); rink.skate(50); rink.hit(); rink.skate(50);
    rink.bench(60);

    const auto& s = det.getStats();
    EXPECT_EQ(s.shiftCount, 2);
    EXPECT_EQ(s.hits, 2);
    EXPECT_EQ(s.falls, 1);
}

TEST_F(HockeyDetectorTest, LightBumpsAndGlidingAreNotHitsOrFalls)
{
    rink.bench(20);
    rink.skate(50);
    rink.bump();          rink.skate(50);
    rink.glideAfterBump(); rink.skate(50);
    rink.bench(40);   // the shift ends: its impacts settle

    EXPECT_EQ(det.getStats().hits, 0);
    EXPECT_EQ(det.getStats().falls, 0);
    ASSERT_EQ(rec.impacts.size(), 2u);
    EXPECT_EQ(rec.impacts[0].kind, HockeyDetector::ImpactKind::BUMP);
    EXPECT_EQ(rec.impacts[1].kind, HockeyDetector::ImpactKind::BUMP);
}

TEST_F(HockeyDetectorTest, LightJoltWithTheWristTurnedIsNotAFall)
{
    rink.bench(20);
    rink.skate(50);
    rink.sitDown();          // changing grip, leaning on the boards
    rink.skate(50);
    rink.bench(40);

    EXPECT_EQ(det.getStats().falls, 0);
    ASSERT_EQ(rec.impacts.size(), 1u);
    EXPECT_EQ(rec.impacts[0].kind, HockeyDetector::ImpactKind::TURN);
}

TEST_F(HockeyDetectorTest, KnockedDownByAHitIsAHitAndAFall)
{
    rink.bench(20);
    rink.skate(50);
    rink.hit();
    rink.skate(3.5f);
    rink.sitDown();          // light landing, but right after a big hit
    rink.skate(50);
    rink.bench(40);

    EXPECT_EQ(det.getStats().hits, 1);
    EXPECT_EQ(det.getStats().falls, 1);
}

TEST_F(HockeyDetectorTest, FallWithoutFreeFallCounts)
{
    rink.bench(20);
    rink.skate(50);
    rink.fallNoFreeFall();
    rink.skate(50);
    rink.bench(40);   // the shift ends: its impacts settle

    EXPECT_EQ(det.getStats().falls, 1);
    ASSERT_EQ(rec.impacts.size(), 1u);
    EXPECT_EQ(rec.impacts[0].freeFallMs, 0);
    EXPECT_EQ(rec.impacts[0].kind, HockeyDetector::ImpactKind::FALL);
}

TEST_F(HockeyDetectorTest, GettingUpAfterAFallIsNotAnotherFall)
{
    rink.bench(20);
    rink.skate(50);
    rink.fall();
    rink.skate(2);
    rink.fallNoFreeFall();   // pushing off the ice: looks like a fall
    rink.skate(1);
    rink.hit();              // and a jolt standing up
    rink.skate(50);
    rink.hit();              // a real collision later counts
    rink.skate(50);
    rink.bench(40);   // the shift ends: its impacts settle

    EXPECT_EQ(det.getStats().falls, 1);
    EXPECT_EQ(det.getStats().hits, 1);
    ASSERT_EQ(rec.impacts.size(), 4u);
    EXPECT_EQ(rec.impacts[1].kind, HockeyDetector::ImpactKind::REPEAT);
    EXPECT_EQ(rec.impacts[2].kind, HockeyDetector::ImpactKind::REPEAT);
}

TEST(HockeyDetectorHr, PeakAverageAndRecovery)
{
    HockeyDetector det;
    Recorder rec;
    det.setListener(&rec);

    uint32_t t = 1000;
    auto run = [&](int seconds, bool skating, int hrStart, int hrEnd) {
        for (int s = 0; s < seconds; ++s) {
            const int hr = hrStart + (hrEnd - hrStart) * s / (seconds > 1 ? seconds - 1 : 1);
            det.addHeartRate(static_cast<uint8_t>(hr), t);
            for (int i = 0; i < 100; ++i) {
                const float tt = static_cast<float>(i) / 100.0f;
                if (skating) {
                    const float w = 2.0f * kPi * 1.4f * tt;
                    det.addSample(4.0f * std::sin(w), 3.0f, 9.3f + 3.0f * std::sin(2 * w),
                                  150.0f * std::sin(w), 80.0f, 0.0f, t);
                } else {
                    det.addSample(0.0f, 3.0f, 9.3f, 0.0f, 0.0f, 0.0f, t);
                }
                t += 10;
            }
        }
    };

    run(20, false, 100, 100);
    run(40, true, 120, 170);     // peaks at 170
    run(90, false, 170, 110);    // drops ~40 bpm in the first 60 s

    const auto& s = det.getStats();
    ASSERT_EQ(s.shiftCount, 1);
    EXPECT_GE(s.lastShiftPeakHr, 165);
    EXPECT_GT(s.lastShiftAvgHr, 130);
    EXPECT_LT(s.lastShiftAvgHr, s.lastShiftPeakHr);
    EXPECT_NEAR(s.lastRecoveryBpm, 40, 8);
    EXPECT_EQ(s.avgRecoveryBpm, s.lastRecoveryBpm);
}

TEST(HockeyDetectorConfig, ThresholdsAreTunable)
{
    HockeyDetector det;
    HockeyDetector::Config c;
    c.impactG = 20.0f;   // nothing in a game reaches 20 g
    det.setConfig(c);
    Rink rink(det);
    rink.bench(20);
    rink.skate(20);
    rink.hit();
    rink.skate(20);
    EXPECT_EQ(det.getStats().hits, 0);
}
