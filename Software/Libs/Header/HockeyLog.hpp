/*******************************************************************************
 * @file   HockeyLog.hpp
 * @brief  CSV logs in the app's folder on the watch (Apps/Hockey/ over USB).
 *
 *         games.csv   - one line per saved game: the hockey stats the FIT
 *                       file has no fields for.
 *         impacts.csv - one line per detected impact with its measurements,
 *                       so the fall/hit thresholds can be tuned from real
 *                       skates.
 *
 *         Numbers are written as integers or fixed-point text: the watch's
 *         C library is the kernel's, so float printf is avoided.
 ******************************************************************************/

#ifndef HOCKEY_LOG_HPP
#define HOCKEY_LOG_HPP

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "SDK/Interfaces/IFileSystem.hpp"

#include "ActivitySummary.hpp"
#include "HockeyDetector.hpp"

class HockeyLog
{
public:
    static constexpr const char* kGamesFile   = "games.csv";
    static constexpr const char* kImpactsFile = "impacts2.csv";   ///< New columns since 1.6.0; impacts.csv is the old log
    static constexpr const char* kShiftsFile  = "shifts.csv";

    explicit HockeyLog(SDK::Interface::IFileSystem& fs) : mFs(fs) {}

    /// Append the game to games.csv. @p local is when it ended, local time.
    /// An older header (fewer columns) is brought up to date first.
    bool appendGame(const ActivitySummary& summary, const std::tm& local);

    /// The latest games from games.csv, newest first, as raw lines.
    bool loadGames(std::vector<std::string>& lines, size_t maxGames);

    /// When a game ended, local time, as games.csv has it.
    struct GameWhen {
        int year = 0, month = 0, day = 0, hour = 0, minute = 0;
    };

    /// Parse one games.csv line. Columns added later (shots, periods) read
    /// as zero / none on older lines.
    static bool parseGame(const std::string& line, ActivitySummary& summary, GameWhen& when);

    static const char kGamesHeader[];

    /// Append one impact. @p sessionUtc ties the lines of one game together;
    /// @p sessionSec is the impact's time into the game (active seconds).
    /// The last column says where: ice (counted), edge (getting on or off
    /// the ice) or bench.
    bool appendImpact(const HockeyDetector::ImpactInfo& impact, uint32_t sessionUtc,
                      uint32_t sessionSec);

    /// Append one shift, in seconds into the game, to shifts.csv.
    bool appendShift(const HockeyDetector::ShiftInfo& shift, uint32_t sessionUtc, uint32_t startSec);

    static const char* kindName(HockeyDetector::ImpactKind kind);
    static const char* whereName(HockeyDetector::ImpactWhere where);

private:
    bool append(const char* path, const char* header, const char* line);
    bool readAll(const char* path, std::string& out, size_t maxBytes, bool* cut = nullptr);
    void upgradeHeader(const char* path, const char* header);

    SDK::Interface::IFileSystem& mFs;
};

#endif // HOCKEY_LOG_HPP
