/*******************************************************************************
 * @file   HockeyDetector.hpp
 * @brief  Shift, fall and hit detection for the Hockey activity.
 *
 *         Fed with the watch's FUSION stream (accelerometer in m/s^2 with
 *         gravity included, gyroscope in deg/s, ~100 Hz) and, optionally,
 *         heart rate. It has no dependency on the kernel, so the host unit
 *         tests drive it with synthetic data.
 *
 *         SHIFTS
 *           Every second of samples is rated "active" or "quiet" from its
 *           mean dynamic acceleration (| |a| - 1 g |) and mean rotation rate.
 *           Skating and stick handling are active; sitting on the bench is
 *           quiet.
 *             - Bench -> ice when at least `enterActiveSec` of the last
 *               `enterWindowSec` seconds were active. The shift is dated
 *               from the first active second of that window.
 *             - Ice -> bench when at most `exitActiveMax` of the last
 *               `exitWindowSec` seconds were active. The shift ends at its
 *               last sustained active second (3 of 4 active), so fidgeting
 *               on the bench does not stretch it. The window is long so that a faceoff or
 *               a stoppage does not split a shift.
 *             - A shift shorter than `minShiftSec` is dropped.
 *
 *         IMPACTS
 *           A sample above `impactG` starts an impact. The `postWindowMs`
 *           that follow decide what it was:
 *             - FALL:  free fall just before it, or lying still after it,
 *                      or the wrist held at a very different angle after.
 *             - STICK: a fast wrist swing just before it and no fall cue
 *                      (a shot or a stick on the boards). Not counted.
 *             - HIT:   anything else at least `hitMinG`, BUMP if lighter.
 *           Impacts count only inside a shift, away from its first
 *           `startMarginMs` and last `endMarginMs` (climbing over the boards,
 *           sitting down on the bench). Shift ends are only known ~25 s
 *           late, so an impact waits (up to `settleMs`) until it is clear
 *           where it fell before it is counted and reported.
 *
 *         HEART RATE
 *           Peak and mean heart rate per shift, and the drop in the first
 *           `recoveryWindowSec` on the bench after a shift.
 *
 *         Every threshold is in Config so tuning from real skates is a
 *         one-line change.
 ******************************************************************************/

#ifndef HOCKEY_DETECTOR_HPP
#define HOCKEY_DETECTOR_HPP

#include <cstdint>
#include <cstddef>

class HockeyDetector
{
public:
    static constexpr float kG = 9.80665f;

    struct Config {
        // -- Shift detection (per-second activity) ---------------------------
        float    activeDynMs2      = 1.5f;   ///< Mean | |a| - g | (m/s^2) for an active second
        float    activeGyroDps     = 60.0f;  ///< Mean |w| (deg/s) for an active second
        uint8_t  enterWindowSec    = 8;
        uint8_t  enterActiveSec    = 6;
        uint8_t  exitWindowSec     = 25;
        uint8_t  exitActiveMax     = 3;
        uint16_t minShiftSec       = 15;

        // -- Impacts ----------------------------------------------------------
        // Tuned on a real beer-league game (Dec 2026): 20 falls / 51 hits
        // logged against ~5-8 real falls and a handful of collisions. Light
        // bumps, hard stops and stick work all reach 3.5-6 g at the wrist.
        float    impactG           = 3.5f;   ///< |a| above this starts an impact (and is logged)
        // Game 2 (Dec 15, outdoor; really 2 falls, ~5 hits): 1.3.0 counted
        // 9 and 9. The real falls were an 11.5 g impact and a 9 g hit with
        // the wrist turning 3 s later; the false ones were 3.5-4.7 g turns.
        float    hitMinG           = 8.5f;   ///< ... but only this hard counts as a hit
        float    fallMinG          = 6.0f;   ///< A fall's own impact is at least this hard,
        uint16_t fallAfterHitMs    = 5000;   ///< ... or it follows a hard hit by this little
        uint16_t postWindowMs      = 3000;   ///< Time after the peak used to classify it
        float    freeFallG         = 0.4f;   ///< |a| below this counts as free fall
        uint16_t freeFallMinMs     = 60;     ///< ... for at least this long, just before the impact
        float    stillDynMs2       = 2.0f;   ///< "Lying still": smoothed dynamic accel below this
        float    stillGyroDps      = 50.0f;  ///< ... and smoothed rotation below this
        uint16_t stillMinMs        = 700;    ///< ... for at least this long after the impact
        float    orientChangeDeg   = 55.0f;  ///< Wrist angle change vs. before the impact
        uint16_t orientHoldMs      = 800;    ///< ... held for at least this long
        /// Without free fall, a fall needs the wrist to end up turned by at
        /// least this much, plus either the turn held or a still spell.
        /// Stillness alone (gliding after a bump) is not enough.
        float    fallOrientDeg     = 60.0f;
        float    shotGyroDps       = 500.0f; ///< Wrist swing just before = stick/shot, not a hit
        /// A fall, then more impacts while getting up; or a scrum of hits.
        /// Within this time of a counted fall nothing else counts, and within
        /// it of a counted hit another hit doesn't (a fall still does).
        uint16_t repeatMs          = 8000;
        uint16_t startMarginMs     = 4000;   ///< First part of a shift: stepping onto the ice
        uint16_t endMarginMs       = 6000;   ///< Last part: climbing over the boards, sitting down
        /// Game 3 (Dec 22, with shifts.csv): every false hit was 19-36 s from
        /// a detected shift edge. Standing at the door and catching your
        /// breath on the bench read as motion, so the watch's shift edges sit
        /// 20-35 s from the real trip over the boards, which hits the wrist
        /// as hard as a collision (9-12 g). So in each shift the first hard
        /// impact this close to the start, and the last this close to the
        /// end, are the climb over the boards, not a hit or fall.
        uint32_t startEdgeMs       = 40000;
        uint32_t endEdgeMs         = 45000;
        /// How long an impact waits to learn whether its shift ended soon
        /// after (>= exit window + 3 s + endEdgeMs).
        uint32_t settleMs          = 75000;

        // -- Heart rate -------------------------------------------------------
        uint16_t recoveryWindowSec = 60;
    };

    /// IGNORED: off the ice. BUMP: on the ice but too light for a hit.
    /// BUMP: too light for a hit. TURN: wrist turned after a light jolt (a
    /// fall cue without a fall's impact). REPEAT: part of the fall or hit
    /// just counted.
    enum class ImpactKind : uint8_t { FALL = 0, HIT, STICK, BUMP, REPEAT, TURN };
    /// Where it happened: only ICE counts. EDGE is a shift's first or last
    /// seconds (getting on or off the ice).
    enum class ImpactWhere : uint8_t { ICE = 0, EDGE, BENCH };

    /// Measurements of one impact, for the tuning log.
    struct ImpactInfo {
        ImpactKind  kind;
        ImpactWhere where;
        uint32_t    timestampMs;  ///< Time of the peak
        float      peakG;
        float      preGyroDps;    ///< Peak rotation in the 0.5 s before
        uint16_t   freeFallMs;    ///< Longest free fall in the 0.5 s before
        uint16_t   stillMs;       ///< Longest still stretch after
        uint16_t   orientHeldMs;  ///< Longest stretch with the wrist angle changed
        float      maxOrientDeg;  ///< Largest smoothed wrist angle change after
        uint16_t   spikeMs;       ///< Time above impactG (a sharp slam vs. a longer shove)
        uint8_t    hr;            ///< Heart rate at the time, 0 if none
    };

    struct ShiftInfo {
        uint32_t startMs;
        uint32_t endMs;
        uint16_t durationSec;
        uint8_t  peakHr;          ///< 0 if no heart rate
        uint8_t  avgHr;
    };

    class IListener {
    public:
        virtual ~IListener() = default;
        virtual void onShiftStart(uint32_t startMs) { (void)startMs; }
        virtual void onShiftEnd(const ShiftInfo& shift) { (void)shift; }
        virtual void onImpact(const ImpactInfo& impact) { (void)impact; }
    };

    struct Stats {
        bool     onIce             = false;
        uint32_t stateSinceMs      = 0;   ///< When the current shift / rest started
        uint16_t shiftCount        = 0;
        uint32_t iceTimeSec        = 0;   ///< Sum of completed shifts
        uint16_t longestShiftSec   = 0;
        uint16_t lastShiftSec      = 0;
        uint16_t falls             = 0;
        uint16_t hits              = 0;
        uint16_t shots             = 0;   ///< Stick impacts after a fast swing, mid-shift (shots and hard passes)
        uint8_t  lastShiftPeakHr   = 0;
        uint8_t  lastShiftAvgHr    = 0;
        uint8_t  lastRecoveryBpm   = 0;   ///< HR drop in the recovery window after the last shift
        uint8_t  avgRecoveryBpm    = 0;
        uint8_t  maxShiftPeakHr    = 0;
    };

    HockeyDetector();

    void setConfig(const Config& config);
    const Config& getConfig() const { return mCfg; }
    void setListener(IListener* listener) { mListener = listener; }

    /// Forget everything (new session).
    void reset();

    /// One FUSION sample. Timestamps must not go backwards.
    void addSample(float ax, float ay, float az,
                   float gx, float gy, float gz,
                   uint32_t timestampMs);

    /// Latest heart rate. 0 means none.
    void addHeartRate(uint8_t bpm, uint32_t timestampMs);

    /// The session was paused: close a shift in progress and stop
    /// analysing until samples arrive again.
    void pause(uint32_t timestampMs);

    /// The session ends: close a shift in progress.
    void finish(uint32_t timestampMs) { pause(timestampMs); }

    const Stats& getStats() const { return mStats; }

    /// Seconds in the current shift (on ice) or rest (bench) at @p nowMs.
    uint32_t currentStateSec(uint32_t nowMs) const;

    /// Ice time including a shift in progress.
    uint32_t iceTimeSec(uint32_t nowMs) const;

    uint16_t averageShiftSec() const;

    /// Time of the latest sample (impacts are reported up to settleMs late).
    uint32_t lastSampleMs() const { return mLastSampleMs; }

private:
    // -- Per-second activity --------------------------------------------------
    static constexpr uint8_t kSecRing = 32;   ///< >= exitWindowSec, enterWindowSec

    struct Second {
        uint32_t startMs;
        bool     active;
    };

    void closeSecond();
    uint8_t countActive(uint8_t lastN, uint32_t* firstActiveMs, uint32_t* lastActiveMs) const;
    void startShift(uint32_t startMs);
    void endShift(uint32_t endMs);
    void updateRecovery(uint32_t nowMs);

    // -- Impacts --------------------------------------------------------------
    static constexpr uint8_t kPreRing = 50;   ///< 0.5 s at 100 Hz

    struct PreSample {
        float    magG;
        float    gyroDps;
        uint32_t timestampMs;
    };

    enum class ImpactPhase : uint8_t { IDLE, PEAK, POST };

    void processImpact(float magG, float dynMs2, float gyroDps, uint32_t ts, uint16_t dt);
    void startImpact(float magG, uint32_t ts);
    void finishImpact();
    /// Settle waiting impacts. In a shift [startMs, endMs] when @p ended,
    /// else by the current state, and then only those older than settleMs.
    void settleImpacts(bool ended, bool validShift, uint32_t startMs, uint32_t endMs, uint32_t nowMs);
    void report(ImpactInfo& impact);
    uint32_t sustainedEndMs() const;
    float angleToPreDeg() const;

    Config     mCfg;
    IListener* mListener = nullptr;
    Stats      mStats;

    // Second accumulator
    bool     mHaveSecond   = false;
    uint32_t mSecStartMs   = 0;
    uint32_t mLastSampleMs = 0;
    uint32_t mLastCountedMs = 0;   ///< Peak time of the latest counted fall or hit
    bool     mLastCountedFall = false;
    bool     mHaveCounted = false;
    uint32_t mLastHardHitMs = 0;   ///< Latest impact of hit strength (not a stick swing)
    bool     mHaveHardHit   = false;
    float    mSecDynSum    = 0.0f;
    float    mSecGyroSum   = 0.0f;
    uint16_t mSecCount     = 0;

    Second   mSecRing[kSecRing] = {};
    uint8_t  mSecHead      = 0;    ///< Next write position
    uint8_t  mSecFilled    = 0;

    // Shift state
    uint32_t mLastActiveMs = 0;  ///< Start of the latest active second
    bool     mStarted      = false;
    uint32_t mShiftStartMs = 0;
    uint32_t mShiftHrSum   = 0;
    uint16_t mShiftHrCount = 0;
    uint8_t  mShiftPeakHr  = 0;
    uint32_t mTotalRecovery = 0;
    uint16_t mRecoveryCount = 0;

    // Recovery tracking after a shift
    bool     mRecovering        = false;
    uint32_t mRecoveryStartMs   = 0;
    uint8_t  mRecoveryStartHr   = 0;
    uint8_t  mRecoveryMinHr     = 0;

    // Heart rate
    uint8_t  mHr   = 0;

    // Gravity estimate (low-pass of accel), and its value ~0.5 s ago
    float    mGrav[3]      = {0.0f, 0.0f, kG};
    bool     mGravInit     = false;
    float    mGravHist[kPreRing][3] = {};

    // Smoothed motion for the "still" test
    float    mSmDyn        = 0.0f;
    float    mSmGyro       = 0.0f;

    // Pre-impact history
    PreSample mPre[kPreRing] = {};
    uint8_t   mPreHead     = 0;
    uint8_t   mPreFilled   = 0;
    uint16_t  mFreeFallRunMs = 0;  ///< Current free-fall run

    // Impact state
    ImpactPhase mPhase     = ImpactPhase::IDLE;
    ImpactInfo  mImpact    = {};
    float       mGravPre[3] = {};
    uint32_t    mBelowSinceMs = 0;
    uint16_t    mStillRunMs  = 0;
    uint16_t    mOrientRunMs = 0;

    // Impacts waiting for their shift to settle (oldest first)
    static constexpr uint8_t kPending = 16;
    bool        mStartEdgeTaken = false;  ///< This shift's climb onto the ice is accounted for
    ImpactInfo  mPending[kPending] = {};
    uint8_t     mPendingCount = 0;
};

#endif // HOCKEY_DETECTOR_HPP
