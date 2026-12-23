/**
 ******************************************************************************
 * @file    Settings.hpp
 * @brief   Hockey app settings.
 ******************************************************************************
 */

#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include <cstdint>

/**
 * @brief Application settings persisted to storage.
 */
struct Settings {
    /// Settings version.
    static constexpr uint8_t kVersion = 2;   ///< 2: shift alert saved in seconds

    /// Shift alert: a buzz when the current shift reaches this length.
    struct ShiftAlert {
        enum Id : uint8_t {
            ID_OFF = 0, ID_SEC_30, ID_SEC_45, ID_SEC_60, ID_SEC_75, ID_SEC_90,
            ID_SEC_105, ID_SEC_120,
            ID_COUNT, ID_DEFAULT = ID_SEC_45
        };
        static constexpr uint16_t kValues[ID_COUNT] = { 0, 30, 45, 60, 75, 90, 105, 120 };

        static constexpr uint16_t toSeconds(Id id) {
            return id < ID_COUNT ? kValues[id] : 0;
        }

        /// The option for @p sec, or ID_DEFAULT if there is none.
        static constexpr Id fromSeconds(uint16_t sec) {
            for (uint8_t i = 0; i < ID_COUNT; ++i) {
                if (kValues[i] == sec) {
                    return static_cast<Id>(i);
                }
            }
            return ID_DEFAULT;
        }
    };

    /// Break alert: one buzz to ask "Period over?" after this long on the
    /// bench in the middle of a period (an intermission that was not ended).
    struct BreakAlert {
        enum Id : uint8_t {
            ID_OFF = 0, ID_MIN_3, ID_MIN_4, ID_MIN_5, ID_MIN_6, ID_MIN_8,
            ID_COUNT, ID_DEFAULT = ID_MIN_5
        };
        static constexpr uint8_t kValues[ID_COUNT] = { 0, 3, 4, 5, 6, 8 };

        static constexpr uint8_t toMinutes(Id id) {
            return id < ID_COUNT ? kValues[id] : 0;
        }

        /// The option for @p min, or ID_DEFAULT if there is none.
        static constexpr Id fromMinutes(uint32_t min) {
            for (uint8_t i = 0; i < ID_COUNT; ++i) {
                if (kValues[i] == min) {
                    return static_cast<Id>(i);
                }
            }
            return ID_DEFAULT;
        }
    };

    // Fields
    uint32_t       version      = kVersion;              ///< Settings version.
    bool           phoneNotifEn = false;                 ///< Phone notifications while the app runs.
    ShiftAlert::Id shiftAlertId = ShiftAlert::ID_DEFAULT; ///< Shift length alert.
    bool           impactLogEn  = true;                  ///< Write impacts.csv (for tuning detection).
    BreakAlert::Id breakAlertId = BreakAlert::ID_DEFAULT; ///< "Period over?" reminder.
};

#endif // SETTINGS_HPP
