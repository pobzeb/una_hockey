
#ifndef COMMANDS_HPP
#define COMMANDS_HPP

#include <cstring>

#include "SDK/Messages/MessageBase.hpp"
#include "SDK/Messages/MessageTypes.hpp"
#include "SDK/Messages/CommandMessages.hpp"

// Application types
#include "Settings.hpp"
#include "Track.hpp"
#include "ActivitySummary.hpp"

// Force 4-byte alignment for all message structures
#pragma pack(push, 4)

namespace CustomMessage {

    // Kernel HR configuration — shared defaults used before first kernel update
    static constexpr uint8_t kHrThresholdsCount                       = 6;
    static constexpr uint8_t kHrThresholdsDefault[kHrThresholdsCount] = { 95, 114, 133, 152, 171, 190 };

    // Application custom commands
    // Service --> GUI
    constexpr SDK::MessageType::Type SETTINGS_UPDATE    = 0x00000001;
    constexpr SDK::MessageType::Type LOCAL_TIME         = 0x00000002;
    constexpr SDK::MessageType::Type BATTERY            = 0x00000003;
    constexpr SDK::MessageType::Type GPS_FIX            = 0x00000004;
    constexpr SDK::MessageType::Type TRACK_STATE_UPDATE = 0x00000005;
    constexpr SDK::MessageType::Type TRACK_DATA_UPDATE  = 0x00000006;
    constexpr SDK::MessageType::Type LAP_END                  = 0x00000007;
    constexpr SDK::MessageType::Type SUMMARY                  = 0x00000008;
    constexpr SDK::MessageType::Type ACCESSORY_STATUS          = 0x00000012;
    constexpr SDK::MessageType::Type BREAK_REMINDER            = 0x00000013;
    constexpr SDK::MessageType::Type HISTORY_LIST              = 0x00000015;

    // GUI --> Service
    constexpr SDK::MessageType::Type SETTINGS_SAVE         = 0x0000000A;
    constexpr SDK::MessageType::Type TRACK_START           = 0x0000000B;
    constexpr SDK::MessageType::Type TRACK_STOP            = 0x0000000C;
    constexpr SDK::MessageType::Type TRACK_PAUSE           = 0x0000000D;
    constexpr SDK::MessageType::Type TRACK_RESUME          = 0x0000000E;
    constexpr SDK::MessageType::Type MANUAL_LAP            = 0x0000000F;
    constexpr SDK::MessageType::Type HISTORY_REQUEST       = 0x00000014;
    constexpr SDK::MessageType::Type HISTORY_OPEN          = 0x00000016;

    // Service <-> GUI
    struct SettingsUpd : public SDK::MessageBase {
        // Application settings
        Settings settings;

        // Kernel settings
        bool    unitsImperial;
        bool    timeFormat12h;   // true = 12-hour clock, false = 24-hour
        uint8_t hrThresholds[kHrThresholdsCount];
        uint8_t hrThresholdsCount;

        SettingsUpd()
            : SDK::MessageBase(SETTINGS_UPDATE)
            , unitsImperial(false)
            , timeFormat12h(false)
            , hrThresholds {}
            , hrThresholdsCount(0)
        {}

        explicit SettingsUpd(Settings settings, bool units, bool timeFormat12h,
                         const uint8_t (&thresholds)[kHrThresholdsCount], uint8_t thresholdCount)
            : SettingsUpd()
        {
            this->settings          = settings;
            this->unitsImperial     = units;
            this->timeFormat12h     = timeFormat12h;
            memcpy(this->hrThresholds, thresholds, sizeof(this->hrThresholds));
            this->hrThresholdsCount = thresholdCount;
        }
    };

    // Service --> GUI
    struct Time : public SDK::MessageBase {
        std::tm localTime;
        Time()
            : SDK::MessageBase(LOCAL_TIME)
            , localTime {}
        {}

        explicit Time(std::tm localTime)
            : Time()
        {
            this->localTime = localTime;
        }
    };

    struct Battery : public SDK::MessageBase {
        uint8_t level;
        Battery()
            : SDK::MessageBase(BATTERY)
            , level(0)
        {}

        explicit Battery(uint8_t level)
            : Battery()
        {
            this->level = level;
        }
    };

    struct GpsFix : public SDK::MessageBase {
        bool state;
        GpsFix()
            : SDK::MessageBase(GPS_FIX)
            , state(false)
        {}

        explicit GpsFix(bool state)
            : GpsFix()
        {
            this->state = state;
        }
    };

    /// A long rest on the bench mid-period: ask whether the period is over.
    struct BreakReminder : public SDK::MessageBase {
        uint32_t benchSec;
        BreakReminder()
            : SDK::MessageBase(BREAK_REMINDER)
            , benchSec(0)
        {}

        explicit BreakReminder(uint32_t benchSec)
            : BreakReminder()
        {
            this->benchSec = benchSec;
        }
    };

    struct TrackStateUpd : public SDK::MessageBase {
        Track::State state;
        TrackStateUpd()
            : SDK::MessageBase(TRACK_STATE_UPDATE)
            , state{}
        {}

        explicit TrackStateUpd(Track::State state)
            : TrackStateUpd()
        {
            this->state = state;
        }
    };

    struct TrackDataUpd : public SDK::MessageBase {
        Track::Data data;
        TrackDataUpd()
            : SDK::MessageBase(TRACK_DATA_UPDATE)
            , data{}
        {}

        explicit TrackDataUpd(const Track::Data &data)
            : TrackDataUpd()
        {
            this->data = data;
        }
    };

    /// A period ended (the lap button). lapNum is the number of periods ended.
    struct LapEnded : public SDK::MessageBase {
        uint32_t lapNum;
        uint32_t timeSec;   ///< Active time in the period
        uint16_t shifts;    ///< Shifts completed in the period
        LapEnded()
            : SDK::MessageBase(LAP_END)
            , lapNum(0)
            , timeSec(0)
            , shifts(0)
        {}

        LapEnded(uint32_t lapNum, uint32_t timeSec, uint16_t shifts)
            : LapEnded()
        {
            this->lapNum  = lapNum;
            this->timeSec = timeSec;
            this->shifts  = shifts;
        }
    };

    struct Summary : public SDK::MessageBase {
        const ActivitySummary* summary; ///< Non-owning pointer; receiver must copy before releaseMessage
        bool history;                   ///< A past game opened from History, not the last game
        Summary()
            : SDK::MessageBase(SUMMARY)
            , summary(nullptr)
            , history(false)
        {}

        explicit Summary(const ActivitySummary* summaryPtr, bool fromHistory = false)
            : Summary()
        {
            this->summary = summaryPtr;
            this->history = fromHistory;
        }
    };

    /// One saved game in the History list.
    struct HistoryEntry {
        uint16_t year;
        uint8_t  month, day, hour, minute;
        uint16_t durationSec;   ///< Capped at 65535
        uint16_t shifts;
    };

    /// The saved games, newest first, sent in chunks of kHistoryChunk.
    static constexpr uint8_t kHistoryMax   = 30;
    static constexpr uint8_t kHistoryChunk = 12;
    struct HistoryList : public SDK::MessageBase {
        uint8_t      total;   ///< Games in the whole list (0: none saved)
        uint8_t      first;   ///< Index of entries[0] in the whole list
        uint8_t      count;   ///< Entries in this chunk
        HistoryEntry entries[kHistoryChunk];
        HistoryList()
            : SDK::MessageBase(HISTORY_LIST), total(0), first(0), count(0), entries{}
        {}
    };



    // External-accessory link status forwarded from the kernel's
    // EVENT_ACCESSORY_STATUS, for the pre-activity HR indicator (WP-S4).
    struct AccessoryStatusUpd : public SDK::MessageBase {
        uint8_t state;     ///< SDK::Accessory::State
        char    name[24];  ///< device name (may be empty)
        AccessoryStatusUpd()
            : SDK::MessageBase(ACCESSORY_STATUS)
            , state(0)
            , name{}
        {}

        explicit AccessoryStatusUpd(uint8_t state, const char* name)
            : AccessoryStatusUpd()
        {
            this->state = state;
            if (name) {
                strncpy(this->name, name, sizeof(this->name) - 1);
            }
        }
    };






    // GUI --> Service
    struct SettingsSave : public SDK::MessageBase {
        // Application settings
        Settings settings;

        SettingsSave()
            : SDK::MessageBase(SETTINGS_SAVE)
        {}

        explicit SettingsSave(Settings settings)
            : SettingsSave()
        {
            this->settings = settings;
        }
    };

    struct TrackStart : public SDK::MessageBase {
        TrackStart() : SDK::MessageBase(TRACK_START) {}
    };

    /// Read a workout from the list in full, for its details screen.

    /// End workout, from the action menu: the run carries on as a free run.


    struct TrackStop : public SDK::MessageBase {
        bool discard;   // If true, tarck will be discarded, otherwise saved
        TrackStop()
            : SDK::MessageBase(TRACK_STOP)
            , discard(false)
        {}

        explicit TrackStop(bool discard)
            : TrackStop()
        {
            this->discard = discard;
        }
    };

    struct TrackPause : public SDK::MessageBase {
        TrackPause() : SDK::MessageBase(TRACK_PAUSE) {}
    };

    struct TrackResume : public SDK::MessageBase {
        TrackResume() : SDK::MessageBase(TRACK_RESUME) {}
    };

    struct ManualLap : public SDK::MessageBase {
        ManualLap() : SDK::MessageBase(MANUAL_LAP) {}
    };

    struct HistoryRequest : public SDK::MessageBase {
        HistoryRequest() : SDK::MessageBase(HISTORY_REQUEST) {}
    };

    /// Open game @p index of the History list (0 = newest); answered with a Summary.
    struct HistoryOpen : public SDK::MessageBase {
        uint8_t index;
        HistoryOpen() : SDK::MessageBase(HISTORY_OPEN), index(0) {}
        explicit HistoryOpen(uint8_t i) : HistoryOpen() { index = i; }
    };


    // The kernel's largest message block is 256 bytes.
    static_assert(sizeof(SettingsUpd) <= 256, "SettingsUpd must fit a message block");
    static_assert(sizeof(TrackDataUpd) <= 256, "TrackDataUpd must fit a message block");
    static_assert(sizeof(HistoryList) <= 256, "HistoryList must fit a message block");

} // namespace CustomMessage

#pragma pack(pop)

#endif // COMMANDS_HPP
