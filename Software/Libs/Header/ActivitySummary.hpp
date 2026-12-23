/**
 ******************************************************************************
 * @file    ActivitySummary.hpp
 * @date    08-04-2025
 * @author  Denys Saienko <denys.saienko@droid-technologies.com>
 * @brief   Summary of the last hockey game.
 ******************************************************************************
 *
 ******************************************************************************
 */

#ifndef ACTIVITY_SUMMARY_HPP
#define ACTIVITY_SUMMARY_HPP

#include <cstdint>
#include <ctime>
#include <vector>

/**
 * @struct PeriodSummary
 * @brief Summary data for one period (what the Run app called a lap).
 */
struct PeriodSummary {
    time_t   duration;    ///< Active time in seconds
    uint16_t shifts;      ///< Completed shifts in the period
    uint32_t iceTimeSec;  ///< Ice time in the period
};

/**
 * @struct ActivitySummary
 * @brief Summary of the last game.
 */
struct ActivitySummary {
    time_t   utc;              ///< When it ended
    time_t   time;             ///< Active time in seconds
    float calories = 0.0f;   ///< kcal
    float    distance;         ///< m (outdoor, with GPS)
    float    speedMax;         ///< m/s
    float    hrMax;            ///< bpm
    float    hrAvg;            ///< bpm
    uint16_t shifts;
    uint32_t iceTimeSec;
    uint16_t longestShiftSec;
    uint16_t avgShiftSec;
    uint16_t falls;
    uint16_t hits;
    uint16_t shots = 0;
    uint8_t  avgRecoveryBpm;   ///< Mean HR drop in the first minute on the bench
    uint8_t  maxShiftPeakHr;

    std::vector<PeriodSummary> periods;
};

#endif // ACTIVITY_SUMMARY_HPP
