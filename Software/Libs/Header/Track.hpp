/**
 ******************************************************************************
 * @file    Track.hpp
 * @date    08-04-2025
 * @author  Denys Saienko <denys.saienko@droid-technologies.com>
 * @brief   Track namespace: state and real-time metrics.
 ******************************************************************************
 *
 ******************************************************************************
 */

#ifndef TRACK_HPP
#define TRACK_HPP

#include <cstdint>
#include <ctime>

namespace Track
{

/**
 * @brief Activity tracking state.
 */
enum class State {
    INACTIVE = 0,
    ACTIVE,
    PAUSED
};

/**
 * @brief Real-time metrics snapshot; updated every second by the Service.
 *
 * Distances in metres, speeds in m/s, times in seconds. A "period" is what
 * the Run app called a lap: the lap button ends one.
 */
struct Data {
    // Session
    std::time_t totalTime   = 0;     ///< Active (unpaused) time
    std::time_t periodTime  = 0;     ///< Active time in this period
    uint16_t    periodNum   = 0;     ///< Periods already ended (current = periodNum + 1)

    // Heart rate, bpm
    float   hr           = 0.0f;
    float   hrTrustLevel = 0.0f;
    uint8_t hrSource     = 0;        ///< SDK HeartRate::Source: 0 none, 1 optical, 2 external
    float   avgHR        = 0.0f;
    float   maxHR        = 0.0f;

    // GPS (outdoor rinks)
    float distance = 0.0f;
    float speed    = 0.0f;
    float maxSpeed = 0.0f;

    float calories = 0.0f;           ///< kcal, from heart-rate zones and weight

    // Hockey
    bool     onIce           = false;
    uint32_t stateSec        = 0;    ///< Current shift (on ice) or rest (bench) length
    uint16_t shiftCount      = 0;    ///< Completed shifts
    uint16_t periodShifts    = 0;    ///< Completed shifts in this period
    uint32_t iceTimeSec      = 0;    ///< Including a shift in progress
    uint16_t lastShiftSec    = 0;
    uint16_t longestShiftSec = 0;
    uint16_t avgShiftSec     = 0;
    uint16_t falls           = 0;
    uint16_t hits            = 0;
    uint16_t shots           = 0;
    uint8_t  lastShiftPeakHr = 0;
    uint8_t  lastRecoveryBpm = 0;    ///< HR drop in the first minute on the bench
    uint8_t  avgRecoveryBpm  = 0;
};

} // namespace Track

#endif // TRACK_HPP
