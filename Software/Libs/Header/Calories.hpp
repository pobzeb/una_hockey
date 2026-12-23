/*******************************************************************************
 * @file   Calories.hpp
 * @brief  Energy from heart-rate zones and body weight: a MET per zone
 *         (the zone model of the UNA SDK's Workout example), MET 1.0 (rest)
 *         below zone 1 or without a heart rate.
 *
 *         kcal per second = MET x weight (kg) / 3600
 ******************************************************************************/

#ifndef CALORIES_HPP
#define CALORIES_HPP

#include <cstdint>

namespace Calories
{
constexpr float kDefaultWeightKg = 75.0f;   ///< When the watch profile has none
constexpr float kRestingMet      = 1.0f;

/// Zone 1..5 for @p bpm against the ascending @p thresholds (zone n starts
/// above thresholds[n-1]), 0 below zone 1 or for no heart rate.
inline uint8_t zone(float bpm, const uint8_t* thresholds, uint8_t count)
{
    if (bpm <= 0.0f || !thresholds) {
        return 0;
    }
    uint8_t z = 0;
    for (uint8_t i = 0; i < count; ++i) {
        if (bpm > thresholds[i]) {
            z = static_cast<uint8_t>(i + 1);
        }
    }
    return z > 5 ? 5 : z;
}

inline float met(uint8_t zone)
{
    static constexpr float kMetByZone[5] = { 2.5f, 4.5f, 7.0f, 10.0f, 12.5f };
    return (zone >= 1 && zone <= 5) ? kMetByZone[zone - 1] : kRestingMet;
}

/// Energy for one second at @p bpm (0 = no heart rate).
inline float kcalPerSecond(float bpm, const uint8_t* thresholds, uint8_t count, float weightKg)
{
    if (!(weightKg > 0.0f)) {
        weightKg = kDefaultWeightKg;
    }
    return met(zone(bpm, thresholds, count)) * weightKg * (1.0f / 3600.0f);
}
} // namespace Calories

#endif // CALORIES_HPP
