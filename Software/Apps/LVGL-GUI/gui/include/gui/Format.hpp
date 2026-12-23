/**
 ******************************************************************************
 * @file    Format.hpp
 * @brief   Value formatting shared by the Run screens.
 *
 * The TouchGFX app formats through touchgfx::Unicode. Here every decimal is
 * produced with integer arithmetic, which keeps the output independent of
 * the float formatting in the kernel's C library export table.
 * Behaviour matches the Run app face for face: "---" below the display
 * minimums, pace rounded to the nearest second, and the same precision steps.
 ******************************************************************************
 */

#ifndef FORMAT_HPP
#define FORMAT_HPP

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "SDK/Utils/Utils.hpp"
#include "gui/model/Model.hpp"

namespace Fmt
{

/// Write @p value with @p decimals digits after the point, rounded half-up.
inline void fixed(char* buf, size_t n, float value, int decimals)
{
    if (value < 0.0f) {
        value = 0.0f;
    }
    uint32_t scale = 1;
    for (int i = 0; i < decimals; ++i) {
        scale *= 10;
    }
    const uint32_t scaled = static_cast<uint32_t>(value * static_cast<float>(scale) + 0.5f);
    const uint32_t whole  = scaled / scale;
    const uint32_t frac   = scaled % scale;
    if (decimals == 0) {
        snprintf(buf, n, "%lu", static_cast<unsigned long>(whole));
    } else {
        snprintf(buf, n, "%lu.%0*lu", static_cast<unsigned long>(whole), decimals,
                 static_cast<unsigned long>(frac));
    }
}

/// Seconds per metre -> seconds per km or per mile. 0 stays 0.
inline float paceUnits(float secPerM, bool imperial)
{
    if (secPerM < 1e-6f) {
        return 0.0f;
    }
    const float secPerKm = secPerM * 1000.0f;
    return imperial ? secPerKm / SDK::Utils::kmToMiles(1.0f) : secPerKm;
}

/// Metres -> km or miles.
inline float distUnits(float metres, bool imperial)
{
    const float km = metres / 1000.0f;
    return imperial ? SDK::Utils::kmToMiles(km) : km;
}

/// "m:ss" for a pace already in display units.
inline void pace(char* buf, size_t n, float paceInUnits)
{
    if (paceInUnits < App::Display::kMinPace) {
        snprintf(buf, n, "---");
        return;
    }
    const auto hms = SDK::Utils::toHMS(static_cast<std::time_t>(paceInUnits + 0.5f));
    // Under an hour: the service sends no pace below 0.5 m/s.
    snprintf(buf, n, "%u:%02u", hms.m, hms.s);
}

/// Session distance: two decimals below 100, one above.
inline void distanceTotal(char* buf, size_t n, float distInUnits)
{
    if (distInUnits < App::Display::kMinDist) {
        snprintf(buf, n, "---");
    } else if (distInUnits < 100.0f) {
        fixed(buf, n, distInUnits, 2);
    } else {
        fixed(buf, n, distInUnits, 1);
    }
}

/// Lap distance: two decimals below 10, one below 100, none above.
inline void distanceLap(char* buf, size_t n, float distInUnits)
{
    if (distInUnits < App::Display::kMinDist) {
        snprintf(buf, n, "---");
    } else if (distInUnits < 10.0f) {
        fixed(buf, n, distInUnits, 2);
    } else if (distInUnits < 100.0f) {
        fixed(buf, n, distInUnits, 1);
    } else {
        fixed(buf, n, distInUnits, 0);
    }
}

/// "h:mm:ss".
inline void hms(char* buf, size_t n, std::time_t sec)
{
    const auto t = SDK::Utils::toHMS(sec);
    snprintf(buf, n, "%u:%02u:%02u", t.h, t.m, t.s);
}

/// "m:ss", or "h:mm" from one hour.
inline void shortTime(char* buf, size_t n, std::time_t sec)
{
    const auto t = SDK::Utils::toHMS(sec);
    if (t.h > 0) {
        snprintf(buf, n, "%u:%02u", t.h, t.m);
    } else {
        snprintf(buf, n, "%u:%02u", t.m, t.s);
    }
}

/// Whole beats per minute, or "---" below the physiological minimum.
inline void heartRate(char* buf, size_t n, float bpm)
{
    if (bpm < App::Display::kMinHR) {
        snprintf(buf, n, "---");
    } else {
        fixed(buf, n, bpm, 0);
    }
}

inline const char* units(bool imperial)
{
    return imperial ? "mi" : "km";
}

/// fixed(), then left-padded with zeros to at least @p width characters
/// (the TouchGFX "%05.02f" style used by the interval distance readout).
inline void fixedPadded(char* buf, size_t n, float value, int decimals, size_t width)
{
    if (n == 0) {
        return;
    }
    char tmp[16];
    fixed(tmp, sizeof(tmp), value, decimals);
    size_t len = strlen(tmp);
    size_t pad = len < width ? width - len : 0;
    // Fit pad + text + terminator in n: drop the padding first, then the text.
    if (pad + len + 1 > n) {
        pad = (n > len + 1) ? n - len - 1 : 0;
        len = n - pad - 1;
    }
    memset(buf, '0', pad);
    memcpy(buf + pad, tmp, len);
    buf[pad + len] = '\0';
}

// --- Hockey texts ------------------------------------------------------------

/// "m:ss" below an hour, else "h:mm:ss".
inline void mmss(char* buf, size_t n, uint32_t sec)
{
    if (sec >= 3600u) {
        snprintf(buf, n, "%u:%02u:%02u", static_cast<unsigned>(sec / 3600u),
                 static_cast<unsigned>((sec / 60u) % 60u), static_cast<unsigned>(sec % 60u));
    } else {
        snprintf(buf, n, "%u:%02u", static_cast<unsigned>(sec / 60u), static_cast<unsigned>(sec % 60u));
    }
}

/// A count, or "---" for none yet when @p dashIfZero.
inline void count(char* buf, size_t n, uint32_t v, bool dashIfZero = false)
{
    if (dashIfZero && v == 0) {
        snprintf(buf, n, "---");
    } else {
        snprintf(buf, n, "%u", static_cast<unsigned>(v));
    }
}

/// "OFF", "<n> sec" under a minute, else "m:ss min".
inline void shiftAlert(char* buf, size_t n, Settings::ShiftAlert::Id id)
{
    const unsigned v = Settings::ShiftAlert::toSeconds(id);
    if (v == 0) {
        snprintf(buf, n, "OFF");
    } else if (v < 60) {
        snprintf(buf, n, "%u sec", v);
    } else {
        snprintf(buf, n, "%u:%02u min", v / 60, v % 60);
    }
}

/// "OFF" or "<n> min".
inline void breakAlert(char* buf, size_t n, Settings::BreakAlert::Id id)
{
    const unsigned v = Settings::BreakAlert::toMinutes(id);
    if (v == 0) {
        snprintf(buf, n, "OFF");
    } else {
        snprintf(buf, n, "%u min", v);
    }
}

/// Period @p num (1-based): "Period 1".."Period 3", then "OT", "OT 2", ...
/// With @p shortForm: "1".."3", "OT", "OT2".
inline void periodName(char* buf, size_t n, uint32_t num, bool shortForm = false)
{
    if (num <= 3) {
        snprintf(buf, n, shortForm ? "%lu" : "Period %lu", static_cast<unsigned long>(num));
    } else if (num == 4) {
        snprintf(buf, n, "OT");
    } else {
        snprintf(buf, n, shortForm ? "OT%lu" : "OT %lu", static_cast<unsigned long>(num - 3));
    }
}

/// Speed in km/h or mph, one decimal.
inline void speed(char* buf, size_t n, float metresPerSec, bool imperial)
{
    fixed(buf, n, metresPerSec * (imperial ? 2.23694f : 3.6f), 1);
}

} // namespace Fmt

#endif // FORMAT_HPP
