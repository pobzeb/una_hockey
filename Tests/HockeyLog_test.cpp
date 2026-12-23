/*******************************************************************************
 * @file   HockeyLog_test.cpp
 * @brief  games.csv and impacts.csv: header once, one line per call, values.
 ******************************************************************************/

#include <gtest/gtest.h>

#include "KernelTestDoubles.hpp"
#include "HockeyLog.hpp"

using SDK::TestSupport::InMemoryFileSystem;

namespace
{
size_t lines(const std::string& s)
{
    size_t n = 0;
    for (char c : s) {
        n += c == '\n' ? 1 : 0;
    }
    return n;
}

ActivitySummary game()
{
    ActivitySummary s{};
    s.time            = 3725;
    s.shifts          = 18;
    s.iceTimeSec      = 1080;
    s.avgShiftSec     = 60;
    s.longestShiftSec = 95;
    s.falls           = 2;
    s.hits            = 5;
    s.hrAvg           = 141.6f;
    s.hrMax           = 187.0f;
    s.maxShiftPeakHr  = 185;
    s.avgRecoveryBpm  = 31;
    s.distance        = 1234.56f;
    s.speedMax        = 6.5f;   // 23.4 km/h
    s.calories        = 612.4f;
    s.shots           = 14;
    s.periods.push_back(PeriodSummary{1180, 6, 360});
    s.periods.push_back(PeriodSummary{1210, 6, 370});
    s.periods.push_back(PeriodSummary{1335, 6, 350});
    return s;
}

std::tm when()
{
    std::tm t{};
    t.tm_year = 2026 - 1900;
    t.tm_mon  = 11;
    t.tm_mday = 3;
    t.tm_hour = 21;
    t.tm_min  = 5;
    return t;
}
} // namespace

TEST(HockeyLog, GameLineAndHeader)
{
    InMemoryFileSystem fs;
    HockeyLog log(fs);
    ASSERT_TRUE(log.appendGame(game(), when()));

    const std::string csv = fs.readFile(HockeyLog::kGamesFile);
    EXPECT_EQ(lines(csv), 2u);
    EXPECT_EQ(csv.rfind("date,time,duration_s,periods,shifts", 0), 0u);
    EXPECT_NE(csv.find("\n2026-12-03,21:05,3725,3,18,1080,60,95,2,5,142,187,185,31,1234.6,23.4,612,"
                       "14,1180/6/360;1210/6/370;1335/6/350\n"),
              std::string::npos) << csv;
}

TEST(HockeyLog, OldHeaderIsUpgradedAndOldLinesKept)
{
    InMemoryFileSystem fs;
    const std::string old =
        "date,time,duration_s,periods,shifts,ice_time_s,avg_shift_s,longest_shift_s,falls,hits,avg_hr,"
        "max_hr,max_shift_hr,avg_recovery_bpm,distance_m,max_speed_kmh,calories_kcal\n"
        "2026-12-10,00:04,3118,2,14,1357,96,184,20,51,124,161,161,8,1279.5,9.8,442\n";
    ASSERT_TRUE(fs.seedFile(HockeyLog::kGamesFile, old));
    HockeyLog log(fs);
    ASSERT_TRUE(log.appendGame(game(), when()));

    const std::string csv = fs.readFile(HockeyLog::kGamesFile);
    EXPECT_EQ(csv.rfind(HockeyLog::kGamesHeader, 0), 0u) << csv;
    EXPECT_EQ(lines(csv), 3u);
    EXPECT_NE(csv.find("\n2026-12-10,00:04,3118,2,14,1357,96,184,20,51,124,161,161,8,1279.5,9.8,442\n"),
              std::string::npos) << csv;
}

TEST(HockeyLog, HistoryReadsNewestFirstAndParsesOldAndNewLines)
{
    InMemoryFileSystem fs;
    const std::string old =
        "date,time,duration_s,periods,shifts,ice_time_s,avg_shift_s,longest_shift_s,falls,hits,avg_hr,"
        "max_hr,max_shift_hr,avg_recovery_bpm,distance_m,max_speed_kmh,calories_kcal\n"
        "2026-12-10,00:04,3118,2,14,1357,96,184,20,51,124,161,161,8,1279.5,9.8,442\n"
        "2026-12-15,23:15,3276,3,15,1756,117,211,9,9,131,170,170,17,2821.1,14.7,530\n";
    ASSERT_TRUE(fs.seedFile(HockeyLog::kGamesFile, old));
    HockeyLog log(fs);
    ASSERT_TRUE(log.appendGame(game(), when()));

    std::vector<std::string> games;
    ASSERT_TRUE(log.loadGames(games, 30));
    ASSERT_EQ(games.size(), 3u);

    ActivitySummary s;
    HockeyLog::GameWhen w;
    ASSERT_TRUE(HockeyLog::parseGame(games[0], s, w));   // newest: the one just saved
    EXPECT_EQ(w.year, 2026); EXPECT_EQ(w.month, 12); EXPECT_EQ(w.day, 3);
    EXPECT_EQ(w.hour, 21);   EXPECT_EQ(w.minute, 5);
    EXPECT_EQ(s.shifts, 18);
    EXPECT_EQ(s.shots, 14);
    ASSERT_EQ(s.periods.size(), 3u);
    EXPECT_EQ(s.periods[1].duration, 1210);
    EXPECT_EQ(s.periods[1].shifts, 6);
    EXPECT_EQ(s.periods[1].iceTimeSec, 370u);
    EXPECT_NEAR(s.distance, 1234.6f, 0.05f);
    EXPECT_NEAR(s.speedMax * 3.6f, 23.4f, 0.05f);

    ASSERT_TRUE(HockeyLog::parseGame(games[2], s, w));   // oldest, pre-1.7 columns
    EXPECT_EQ(w.day, 10);
    EXPECT_EQ(s.falls, 20);
    EXPECT_EQ(s.hits, 51);
    EXPECT_EQ(s.shots, 0);
    EXPECT_TRUE(s.periods.empty());
    EXPECT_EQ(s.time, 3118);
    EXPECT_NEAR(s.calories, 442.0f, 0.5f);

    ASSERT_TRUE(log.loadGames(games, 2));
    EXPECT_EQ(games.size(), 2u);
}

TEST(HockeyLog, AppendsWithoutRepeatingHeader)
{
    InMemoryFileSystem fs;
    HockeyLog log(fs);
    ASSERT_TRUE(log.appendGame(game(), when()));
    ASSERT_TRUE(log.appendGame(game(), when()));
    const std::string csv = fs.readFile(HockeyLog::kGamesFile);
    EXPECT_EQ(lines(csv), 3u);
    EXPECT_EQ(csv.find("date,", 1), std::string::npos);
}

TEST(HockeyLog, ImpactLine)
{
    InMemoryFileSystem fs;
    HockeyLog log(fs);
    HockeyDetector::ImpactInfo i{};
    i.kind         = HockeyDetector::ImpactKind::FALL;
    i.peakG        = 5.256f;
    i.preGyroDps   = 210.4f;
    i.freeFallMs   = 80;
    i.stillMs      = 900;
    i.orientHeldMs = 1200;
    i.maxOrientDeg = 71.6f;
    i.where        = HockeyDetector::ImpactWhere::ICE;
    ASSERT_TRUE(log.appendImpact(i, 1796331900u, 754u));
    i.kind  = HockeyDetector::ImpactKind::HIT;
    i.where = HockeyDetector::ImpactWhere::EDGE;
    ASSERT_TRUE(log.appendImpact(i, 1796331900u, 900u));

    const std::string csv = fs.readFile(HockeyLog::kImpactsFile);
    EXPECT_EQ(lines(csv), 3u);
    EXPECT_NE(csv.find("\n1796331900,754,fall,5.26,210,80,900,1200,72,ice,0,0\n"), std::string::npos) << csv;
    EXPECT_NE(csv.find("\n1796331900,900,hit,5.26,210,80,900,1200,72,edge,0,0\n"), std::string::npos) << csv;
}
