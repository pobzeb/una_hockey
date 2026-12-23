/*******************************************************************************
 * @file   HockeyDetector.cpp
 * @brief  Shift, fall and hit detection for the Hockey activity.
 *         See HockeyDetector.hpp for the algorithm.
 ******************************************************************************/

#include "HockeyDetector.hpp"

#include <cmath>

namespace
{
/// Gravity low-pass time constant: long enough to smooth out arm swing.
constexpr float kGravTauMs = 500.0f;
/// Time constant of the smoothed motion used for the "lying still" test.
constexpr float kMotionTauMs = 200.0f;
/// A gap this long between samples means the stream stopped (pause).
constexpr uint32_t kGapMs = 2000;
/// Time below the impact threshold that ends the peak.
constexpr uint32_t kPeakEndMs = 50;
constexpr float kRadToDeg = 57.2957795f;

uint16_t clampMs(uint32_t v)
{
    return v > 0xFFFFu ? 0xFFFFu : static_cast<uint16_t>(v);
}
} // namespace

HockeyDetector::HockeyDetector()
{
    reset();
}

void HockeyDetector::setConfig(const Config& config)
{
    mCfg = config;
    if (mCfg.enterWindowSec > kSecRing) { mCfg.enterWindowSec = kSecRing; }
    if (mCfg.exitWindowSec  > kSecRing) { mCfg.exitWindowSec  = kSecRing; }
    if (mCfg.enterActiveSec > mCfg.enterWindowSec) { mCfg.enterActiveSec = mCfg.enterWindowSec; }
}

void HockeyDetector::reset()
{
    mStats        = Stats{};
    mHaveSecond   = false;
    mSecStartMs   = 0;
    mLastSampleMs = 0;
    mSecDynSum    = 0.0f;
    mSecGyroSum   = 0.0f;
    mSecCount     = 0;
    mSecHead      = 0;
    mSecFilled    = 0;
    mShiftStartMs = 0;
    mShiftHrSum   = 0;
    mShiftHrCount = 0;
    mShiftPeakHr  = 0;
    mTotalRecovery = 0;
    mRecoveryCount = 0;
    mRecovering   = false;
    mHr           = 0;
    mGravInit     = false;
    mSmDyn        = 0.0f;
    mSmGyro       = 0.0f;
    mPreHead      = 0;
    mPreFilled    = 0;
    mFreeFallRunMs = 0;
    mPhase        = ImpactPhase::IDLE;
    mPendingCount = 0;
    mHaveHardHit  = false;
    mLastHardHitMs = 0;
    mLastCountedMs   = 0;
    mLastCountedFall = false;
    mHaveCounted     = false;
    mLastActiveMs = 0;
    mStarted      = false;
}

// =============================================================================
// Samples
// =============================================================================

void HockeyDetector::addSample(float ax, float ay, float az,
                               float gx, float gy, float gz,
                               uint32_t ts)
{
    if (!mStarted) {
        mStarted = true;
        mStats.stateSinceMs = ts;
    }

    uint32_t dt = 10;
    bool gap = false;
    if (mHaveSecond) {
        uint32_t d = ts - mLastSampleMs;
        if (d >= kGapMs) {
            gap = true;
        } else {
            dt = d == 0 ? 1 : (d > 100 ? 100 : d);
        }
    }
    mLastSampleMs = ts;

    const float mag    = std::sqrt(ax * ax + ay * ay + az * az);
    const float magG   = mag / kG;
    const float dyn    = std::fabs(mag - kG);
    const float gyro   = std::sqrt(gx * gx + gy * gy + gz * gz);
    const float dtf    = static_cast<float>(dt);

    // Gravity estimate
    if (!mGravInit || gap) {
        mGrav[0] = ax; mGrav[1] = ay; mGrav[2] = az;
        mGravInit = true;
        mSmDyn = dyn;
        mSmGyro = gyro;
    } else {
        const float a = dtf / (kGravTauMs + dtf);
        mGrav[0] += a * (ax - mGrav[0]);
        mGrav[1] += a * (ay - mGrav[1]);
        mGrav[2] += a * (az - mGrav[2]);
        const float m = dtf / (kMotionTauMs + dtf);
        mSmDyn  += m * (dyn  - mSmDyn);
        mSmGyro += m * (gyro - mSmGyro);
    }

    if (gap) {
        // The stream restarted: old history no longer describes "just before".
        mPreFilled = 0;
        mPreHead   = 0;
        mFreeFallRunMs = 0;
        mPhase     = ImpactPhase::IDLE;
        mHaveSecond = false;
    }

    processImpact(magG, dyn, gyro, ts, static_cast<uint16_t>(dt));

    // Pre-impact history (written after processImpact so it sees only the past)
    mPre[mPreHead] = PreSample{magG, gyro, ts};
    mGravHist[mPreHead][0] = mGrav[0];
    mGravHist[mPreHead][1] = mGrav[1];
    mGravHist[mPreHead][2] = mGrav[2];
    mPreHead = static_cast<uint8_t>((mPreHead + 1) % kPreRing);
    if (mPreFilled < kPreRing) { ++mPreFilled; }

    // Per-second activity
    if (!mHaveSecond) {
        mHaveSecond = true;
        mSecStartMs = ts;
        mSecDynSum  = 0.0f;
        mSecGyroSum = 0.0f;
        mSecCount   = 0;
    }
    mSecDynSum  += dyn;
    mSecGyroSum += gyro;
    ++mSecCount;

    while (ts - mSecStartMs >= 1000u) {
        closeSecond();
        mSecStartMs += 1000u;
        mSecDynSum  = 0.0f;
        mSecGyroSum = 0.0f;
        mSecCount   = 0;
    }
}

void HockeyDetector::addHeartRate(uint8_t bpm, uint32_t ts)
{
    (void)ts;
    mHr = bpm;
    if (bpm == 0) { return; }

    if (mStats.onIce) {
        mShiftHrSum += bpm;
        ++mShiftHrCount;
        if (bpm > mShiftPeakHr) { mShiftPeakHr = bpm; }
    }
}

void HockeyDetector::pause(uint32_t ts)
{
    if (mStats.onIce) {
        uint32_t end = mLastActiveMs + 1000u;
        if (end < mShiftStartMs || end > ts) { end = ts; }
        endShift(end);
    }
    settleImpacts(true, false, 0, 0, ts);   // anything left was off the ice
    mRecovering = false;
    mHaveSecond = false;
    mSecFilled  = 0;
    mSecHead    = 0;
    mPreFilled  = 0;
    mPreHead    = 0;
    mFreeFallRunMs = 0;
    mPhase      = ImpactPhase::IDLE;
    mGravInit   = false;
    mStats.stateSinceMs = ts;
}

// =============================================================================
// Shifts
// =============================================================================

void HockeyDetector::closeSecond()
{
    bool active = false;
    if (mSecCount > 0) {
        const float n = static_cast<float>(mSecCount);
        active = (mSecDynSum / n > mCfg.activeDynMs2) || (mSecGyroSum / n > mCfg.activeGyroDps);
    }

    mSecRing[mSecHead] = Second{mSecStartMs, active};
    mSecHead = static_cast<uint8_t>((mSecHead + 1) % kSecRing);
    if (mSecFilled < kSecRing) { ++mSecFilled; }
    if (active) { mLastActiveMs = mSecStartMs; }

    if (!mStats.onIce) {
        if (mSecFilled >= mCfg.enterWindowSec) {
            uint32_t first = 0;
            if (countActive(mCfg.enterWindowSec, &first, nullptr) >= mCfg.enterActiveSec) {
                startShift(first);
            }
        }
    } else if (mSecFilled >= mCfg.exitWindowSec) {
        if (countActive(mCfg.exitWindowSec, nullptr, nullptr) <= mCfg.exitActiveMax) {
            endShift(sustainedEndMs());
        }
    }

    // Impacts old enough to know where they happened.
    settleImpacts(false, false, 0, 0, mSecStartMs + 1000u);

    updateRecovery(mSecStartMs + 1000u);
}

uint32_t HockeyDetector::sustainedEndMs() const
{
    // Newest first: the latest active second with at least 2 of the 3 before
    // it active too. Lone active seconds on the bench don't stretch a shift.
    const uint8_t n = mSecFilled;
    for (uint8_t back = 0; back + 3 < n; ++back) {
        const uint8_t idx = static_cast<uint8_t>((mSecHead + kSecRing - 1 - back) % kSecRing);
        if (!mSecRing[idx].active) { continue; }
        uint8_t before = 0;
        for (uint8_t k = 1; k <= 3; ++k) {
            if (mSecRing[(mSecHead + kSecRing - 1 - back - k) % kSecRing].active) { ++before; }
        }
        if (before >= 2) {
            const uint32_t end = mSecRing[idx].startMs + 1000u;
            return end > mShiftStartMs ? end : mLastActiveMs + 1000u;
        }
    }
    return mLastActiveMs + 1000u;
}

uint8_t HockeyDetector::countActive(uint8_t lastN, uint32_t* firstActiveMs, uint32_t* lastActiveMs) const
{
    uint8_t n = lastN > mSecFilled ? mSecFilled : lastN;
    uint8_t count = 0;
    bool haveFirst = false;
    for (uint8_t i = 0; i < n; ++i) {
        // oldest of the last n first
        uint8_t idx = static_cast<uint8_t>((mSecHead + kSecRing - n + i) % kSecRing);
        if (mSecRing[idx].active) {
            ++count;
            if (!haveFirst && firstActiveMs) { *firstActiveMs = mSecRing[idx].startMs; haveFirst = true; }
            if (lastActiveMs) { *lastActiveMs = mSecRing[idx].startMs; }
        }
    }
    return count;
}

void HockeyDetector::startShift(uint32_t startMs)
{
    if (mRecovering) {
        // Back on the ice before the recovery window ended: no reading.
        mRecovering = false;
    }
    mStats.onIce        = true;
    mStats.stateSinceMs = startMs;
    mStartEdgeTaken     = false;
    mShiftStartMs = startMs;
    mShiftHrSum   = 0;
    mShiftHrCount = 0;
    mShiftPeakHr  = 0;
    if (mHr > 0) {
        mShiftHrSum   = mHr;
        mShiftHrCount = 1;
        mShiftPeakHr  = mHr;
    }
    if (mListener) { mListener->onShiftStart(startMs); }
}

void HockeyDetector::endShift(uint32_t endMs)
{
    mStats.onIce        = false;
    mStats.stateSinceMs = endMs;

    const uint32_t durMs = endMs > mShiftStartMs ? endMs - mShiftStartMs : 0;
    const uint16_t dur   = static_cast<uint16_t>(durMs / 1000u > 0xFFFFu ? 0xFFFFu : durMs / 1000u);
    // Every waiting impact is from this shift or the bench before it.
    settleImpacts(true, dur >= mCfg.minShiftSec, mShiftStartMs, endMs, endMs);
    if (dur < mCfg.minShiftSec) {
        return;
    }

    ShiftInfo info{};
    info.startMs     = mShiftStartMs;
    info.endMs       = endMs;
    info.durationSec = dur;
    info.peakHr      = mShiftPeakHr;
    info.avgHr       = mShiftHrCount ? static_cast<uint8_t>(mShiftHrSum / mShiftHrCount) : 0;

    ++mStats.shiftCount;
    mStats.iceTimeSec     += dur;
    mStats.lastShiftSec    = dur;
    if (dur > mStats.longestShiftSec) { mStats.longestShiftSec = dur; }
    mStats.lastShiftPeakHr = info.peakHr;
    mStats.lastShiftAvgHr  = info.avgHr;
    if (info.peakHr > mStats.maxShiftPeakHr) { mStats.maxShiftPeakHr = info.peakHr; }

    if (mHr > 0) {
        mRecovering      = true;
        mRecoveryStartMs = endMs;
        mRecoveryStartHr = mShiftPeakHr > mHr ? mShiftPeakHr : mHr;
    }

    if (mListener) { mListener->onShiftEnd(info); }
}

void HockeyDetector::updateRecovery(uint32_t nowMs)
{
    if (!mRecovering) { return; }
    if (nowMs - mRecoveryStartMs < static_cast<uint32_t>(mCfg.recoveryWindowSec) * 1000u) { return; }

    mRecovering = false;
    if (mHr == 0) { return; }
    const uint8_t drop = mRecoveryStartHr > mHr ? static_cast<uint8_t>(mRecoveryStartHr - mHr) : 0;
    mStats.lastRecoveryBpm = drop;
    mTotalRecovery += drop;
    ++mRecoveryCount;
    mStats.avgRecoveryBpm = static_cast<uint8_t>(mTotalRecovery / mRecoveryCount);
}

uint32_t HockeyDetector::currentStateSec(uint32_t nowMs) const
{
    return nowMs > mStats.stateSinceMs ? (nowMs - mStats.stateSinceMs) / 1000u : 0;
}

uint32_t HockeyDetector::iceTimeSec(uint32_t nowMs) const
{
    uint32_t t = mStats.iceTimeSec;
    if (mStats.onIce && nowMs > mShiftStartMs) {
        t += (nowMs - mShiftStartMs) / 1000u;
    }
    return t;
}

uint16_t HockeyDetector::averageShiftSec() const
{
    return mStats.shiftCount ? static_cast<uint16_t>(mStats.iceTimeSec / mStats.shiftCount) : 0;
}

// =============================================================================
// Impacts
// =============================================================================

void HockeyDetector::processImpact(float magG, float dynMs2, float gyroDps, uint32_t ts, uint16_t dt)
{
    (void)dynMs2;

    switch (mPhase) {
    case ImpactPhase::IDLE:
        if (magG > mCfg.impactG) {
            startImpact(magG, ts);
        }
        break;

    case ImpactPhase::PEAK:
        if (magG > mCfg.impactG) {
            mImpact.spikeMs = clampMs(static_cast<uint32_t>(mImpact.spikeMs) + dt);
        }
        if (magG > mImpact.peakG) {
            mImpact.peakG       = magG;
            mImpact.timestampMs = ts;
        }
        if (magG < mCfg.impactG) {
            if (mBelowSinceMs == 0) {
                mBelowSinceMs = ts;
            } else if (ts - mBelowSinceMs >= kPeakEndMs) {
                mPhase       = ImpactPhase::POST;
                mStillRunMs  = 0;
                mOrientRunMs = 0;
            }
        } else {
            mBelowSinceMs = 0;
        }
        break;

    case ImpactPhase::POST: {
        if (mSmDyn < mCfg.stillDynMs2 && mSmGyro < mCfg.stillGyroDps) {
            mStillRunMs = clampMs(mStillRunMs + dt);
            if (mStillRunMs > mImpact.stillMs) { mImpact.stillMs = mStillRunMs; }
        } else {
            mStillRunMs = 0;
        }

        const float angle = angleToPreDeg();
        if (angle > mImpact.maxOrientDeg) { mImpact.maxOrientDeg = angle; }
        if (angle > mCfg.orientChangeDeg) {
            mOrientRunMs = clampMs(mOrientRunMs + dt);
            if (mOrientRunMs > mImpact.orientHeldMs) { mImpact.orientHeldMs = mOrientRunMs; }
        } else {
            mOrientRunMs = 0;
        }

        if (ts - mImpact.timestampMs >= mCfg.postWindowMs) {
            finishImpact();
        }
        break;
    }
    }

    (void)gyroDps;
}

void HockeyDetector::startImpact(float magG, uint32_t ts)
{
    mPhase        = ImpactPhase::PEAK;
    mBelowSinceMs = 0;
    mImpact       = ImpactInfo{};
    mImpact.kind        = ImpactKind::BUMP;
    mImpact.where       = ImpactWhere::BENCH;
    mImpact.timestampMs = ts;
    mImpact.peakG       = magG;
    mImpact.spikeMs     = 10;
    mImpact.hr          = mHr;

    // Look back over the pre-impact history (oldest first).
    float    preGyro  = 0.0f;
    uint32_t ffRun    = 0;
    uint32_t ffBest   = 0;
    uint32_t prevTs   = 0;
    for (uint8_t i = 0; i < mPreFilled; ++i) {
        uint8_t idx = static_cast<uint8_t>((mPreHead + kPreRing - mPreFilled + i) % kPreRing);
        const PreSample& s = mPre[idx];
        if (s.gyroDps > preGyro) { preGyro = s.gyroDps; }
        uint32_t d = (i == 0) ? 10u : s.timestampMs - prevTs;
        if (d > 100u) { d = 100u; }
        prevTs = s.timestampMs;
        if (s.magG < mCfg.freeFallG) {
            ffRun += d;
            if (ffRun > ffBest) { ffBest = ffRun; }
        } else {
            ffRun = 0;
        }
    }
    mImpact.preGyroDps = preGyro;
    mImpact.freeFallMs = clampMs(ffBest);

    // Wrist orientation before the impact: the oldest gravity estimate kept.
    if (mPreFilled > 0) {
        uint8_t oldest = static_cast<uint8_t>((mPreHead + kPreRing - mPreFilled) % kPreRing);
        mGravPre[0] = mGravHist[oldest][0];
        mGravPre[1] = mGravHist[oldest][1];
        mGravPre[2] = mGravHist[oldest][2];
    } else {
        mGravPre[0] = mGrav[0];
        mGravPre[1] = mGrav[1];
        mGravPre[2] = mGrav[2];
    }

}

void HockeyDetector::finishImpact()
{
    mPhase = ImpactPhase::IDLE;

    // Free fall is decisive. Otherwise the wrist must end up turned (hand on
    // the ice) and stay turned or still; stillness alone is just gliding.
    const bool turned  = mImpact.maxOrientDeg >= mCfg.fallOrientDeg;
    const bool fallCue = mImpact.freeFallMs >= mCfg.freeFallMinMs
                      || (turned && (mImpact.orientHeldMs >= mCfg.orientHoldMs ||
                                     mImpact.stillMs      >= mCfg.stillMinMs));

    // A fall also needs a real impact: its own, or a hard hit just before
    // (knocked down). Light jolts with the wrist turned are sitting down on
    // the bench, leaning on the boards, changing grip.
    const bool shot     = mImpact.preGyroDps >= mCfg.shotGyroDps;
    const bool knocked  = mHaveHardHit && mImpact.timestampMs - mLastHardHitMs <= mCfg.fallAfterHitMs;
    const bool hardFall = mImpact.peakG >= mCfg.fallMinG || knocked;
    if (!shot && mImpact.peakG >= mCfg.hitMinG) {
        mHaveHardHit   = true;
        mLastHardHitMs = mImpact.timestampMs;
    }

    if (fallCue && hardFall) {
        mImpact.kind = ImpactKind::FALL;
    } else if (fallCue) {
        mImpact.kind = ImpactKind::TURN;
    } else if (shot) {
        mImpact.kind = ImpactKind::STICK;
    } else if (mImpact.peakG >= mCfg.hitMinG) {
        mImpact.kind = ImpactKind::HIT;
    } else {
        mImpact.kind = ImpactKind::BUMP;
    }

    // Wait to learn where it happened. A full queue settles its oldest now.
    if (mPendingCount == kPending) {
        mPending[0].where = mStats.onIce && mPending[0].timestampMs >= mShiftStartMs + mCfg.startMarginMs
                                ? ImpactWhere::ICE : ImpactWhere::BENCH;
        report(mPending[0]);
        for (uint8_t i = 1; i < mPendingCount; ++i) { mPending[i - 1] = mPending[i]; }
        --mPendingCount;
    }
    mPending[mPendingCount++] = mImpact;
}

void HockeyDetector::settleImpacts(bool ended, bool validShift, uint32_t startMs, uint32_t endMs,
                                   uint32_t nowMs)
{
    auto candidate = [](const ImpactInfo& i) {
        return i.kind == ImpactKind::FALL || i.kind == ImpactKind::HIT;
    };
    // The first hard impact near the start of a shift is the climb onto the ice.
    auto startEdge = [&](ImpactInfo& i, uint32_t shiftStart) {
        if (!candidate(i) || mStartEdgeTaken || i.where == ImpactWhere::BENCH) { return; }
        if (i.timestampMs - shiftStart <= mCfg.startEdgeMs) {
            i.where = ImpactWhere::EDGE;
            mStartEdgeTaken = true;
        }
    };

    uint8_t done = 0;
    if (ended) {
        // Every waiting impact belongs to this shift or the bench before it.
        for (; done < mPendingCount; ++done) {
            ImpactInfo& i = mPending[done];
            const uint32_t t = i.timestampMs;
            const bool in = validShift && t >= startMs && t <= endMs;
            const bool interior = in && t >= startMs + mCfg.startMarginMs &&
                                  t + mCfg.endMarginMs <= endMs;
            i.where = interior ? ImpactWhere::ICE : in ? ImpactWhere::EDGE : ImpactWhere::BENCH;
            if (in) { startEdge(i, startMs); }
        }
        // The last hard impact near the end is the climb back over the boards,
        // unless one was already in the last seconds.
        if (validShift) {
            int  last      = -1;
            bool climbSeen = false;
            for (uint8_t k = 0; k < done; ++k) {
                const ImpactInfo& i = mPending[k];
                if (!candidate(i) || i.where == ImpactWhere::BENCH) { continue; }
                if (endMs - i.timestampMs > mCfg.endEdgeMs) { continue; }
                if (i.where == ImpactWhere::EDGE && i.timestampMs + mCfg.endMarginMs > endMs) {
                    climbSeen = true;
                }
                if (i.where == ImpactWhere::ICE) { last = k; }
            }
            if (!climbSeen && last >= 0) { mPending[last].where = ImpactWhere::EDGE; }
        }
        for (uint8_t k = 0; k < done; ++k) { report(mPending[k]); }
    } else {
        for (; done < mPendingCount; ++done) {
            ImpactInfo& i = mPending[done];
            const uint32_t t = i.timestampMs;
            if (nowMs - t < mCfg.settleMs) { break; }   // too recent: wait (queue is in order)
            // Older than settleMs and the shift is still going: its end is
            // more than endEdgeMs away.
            if (!mStats.onIce || t < mShiftStartMs) {
                i.where = ImpactWhere::BENCH;
            } else {
                i.where = t >= mShiftStartMs + mCfg.startMarginMs ? ImpactWhere::ICE : ImpactWhere::EDGE;
                startEdge(i, mShiftStartMs);
            }
            report(i);
        }
    }
    for (uint8_t k = done; k < mPendingCount; ++k) { mPending[k - done] = mPending[k]; }
    mPendingCount = static_cast<uint8_t>(mPendingCount - done);
}

void HockeyDetector::report(ImpactInfo& impact)
{
    if (impact.kind == ImpactKind::STICK && impact.where == ImpactWhere::ICE) {
        ++mStats.shots;
    }
    const bool counted = impact.where == ImpactWhere::ICE &&
                         (impact.kind == ImpactKind::FALL || impact.kind == ImpactKind::HIT);
    if (counted && mHaveCounted && impact.timestampMs - mLastCountedMs < mCfg.repeatMs &&
        (mLastCountedFall || impact.kind == ImpactKind::HIT)) {
        impact.kind = ImpactKind::REPEAT;
    } else if (counted) {
        mHaveCounted     = true;
        mLastCountedMs   = impact.timestampMs;
        mLastCountedFall = impact.kind == ImpactKind::FALL;
        if (mLastCountedFall) { ++mStats.falls; } else { ++mStats.hits; }
    }

    if (mListener) { mListener->onImpact(impact); }
}

float HockeyDetector::angleToPreDeg() const
{
    const float dot = mGrav[0] * mGravPre[0] + mGrav[1] * mGravPre[1] + mGrav[2] * mGravPre[2];
    const float n1  = std::sqrt(mGrav[0] * mGrav[0] + mGrav[1] * mGrav[1] + mGrav[2] * mGrav[2]);
    const float n2  = std::sqrt(mGravPre[0] * mGravPre[0] + mGravPre[1] * mGravPre[1] + mGravPre[2] * mGravPre[2]);
    if (n1 < 1e-3f || n2 < 1e-3f) { return 0.0f; }
    float c = dot / (n1 * n2);
    if (c > 1.0f)  { c = 1.0f; }
    if (c < -1.0f) { c = -1.0f; }
    return std::acos(c) * kRadToDeg;
}
