/*******************************************************************************
 * @file   HockeyLog.cpp
 * @brief  CSV logs in the app's folder. See HockeyLog.hpp.
 ******************************************************************************/

#include "HockeyLog.hpp"

#include <cstdio>
#include <cstring>
#include <memory>

namespace
{
/// A non-negative float as "int.frac" with @p decimals (1 or 2) digits.
void fixed(char* out, size_t len, float v, unsigned decimals)
{
    if (!(v > 0.0f)) { v = 0.0f; }   // also catches NaN
    const unsigned scale = decimals == 1 ? 10u : 100u;
    const uint32_t s = static_cast<uint32_t>(v * static_cast<float>(scale) + 0.5f);
    if (decimals == 1) {
        snprintf(out, len, "%lu.%01lu", static_cast<unsigned long>(s / scale),
                 static_cast<unsigned long>(s % scale));
    } else {
        snprintf(out, len, "%lu.%02lu", static_cast<unsigned long>(s / scale),
                 static_cast<unsigned long>(s % scale));
    }
}
} // namespace

const char* HockeyLog::kindName(HockeyDetector::ImpactKind kind)
{
    switch (kind) {
        case HockeyDetector::ImpactKind::FALL:  return "fall";
        case HockeyDetector::ImpactKind::HIT:   return "hit";
        case HockeyDetector::ImpactKind::STICK: return "stick";
        case HockeyDetector::ImpactKind::BUMP:  return "bump";
        case HockeyDetector::ImpactKind::TURN:  return "turn";
        default:                                return "repeat";
    }
}

const char* HockeyLog::whereName(HockeyDetector::ImpactWhere where)
{
    switch (where) {
        case HockeyDetector::ImpactWhere::ICE:  return "ice";
        case HockeyDetector::ImpactWhere::EDGE: return "edge";
        default:                                return "bench";
    }
}

const char HockeyLog::kGamesHeader[] =
    "date,time,duration_s,periods,shifts,ice_time_s,avg_shift_s,longest_shift_s,"
    "falls,hits,avg_hr,max_hr,max_shift_hr,avg_recovery_bpm,distance_m,max_speed_kmh,calories_kcal,"
    "shots,period_detail\n";

bool HockeyLog::appendGame(const ActivitySummary& s, const std::tm& t)
{
    char dist[16];
    char speed[16];
    fixed(dist, sizeof(dist), s.distance, 1);
    fixed(speed, sizeof(speed), s.speedMax * 3.6f, 1);

    // Per period "duration/shifts/ice" in seconds, separated by ';'.
    char detail[200] = "";
    size_t used = 0;
    for (size_t i = 0; i < s.periods.size() && used + 24 < sizeof(detail); ++i) {
        const PeriodSummary& p = s.periods[i];
        used += static_cast<size_t>(snprintf(detail + used, sizeof(detail) - used, "%s%lu/%u/%lu",
                                             i ? ";" : "", static_cast<unsigned long>(p.duration),
                                             static_cast<unsigned>(p.shifts),
                                             static_cast<unsigned long>(p.iceTimeSec)));
    }

    char line[400];
    snprintf(line, sizeof(line),
             "%04d-%02d-%02d,%02d:%02d,%lu,%u,%u,%lu,%u,%u,%u,%u,%u,%u,%u,%u,%s,%s,%u,%u,%s\n",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min,
             static_cast<unsigned long>(s.time),
             static_cast<unsigned>(s.periods.size()),
             static_cast<unsigned>(s.shifts),
             static_cast<unsigned long>(s.iceTimeSec),
             static_cast<unsigned>(s.avgShiftSec),
             static_cast<unsigned>(s.longestShiftSec),
             static_cast<unsigned>(s.falls),
             static_cast<unsigned>(s.hits),
             static_cast<unsigned>(s.hrAvg + 0.5f),
             static_cast<unsigned>(s.hrMax + 0.5f),
             static_cast<unsigned>(s.maxShiftPeakHr),
             static_cast<unsigned>(s.avgRecoveryBpm),
             dist, speed,
             static_cast<unsigned>(s.calories > 0.0f ? s.calories + 0.5f : 0.0f),
             static_cast<unsigned>(s.shots),
             detail);
    upgradeHeader(kGamesFile, kGamesHeader);
    return append(kGamesFile, kGamesHeader, line);
}

namespace
{
/// Unsigned integer at @p p; moves @p p past it.
uint32_t takeUint(const char*& p)
{
    uint32_t v = 0;
    while (*p >= '0' && *p <= '9') { v = v * 10u + static_cast<uint32_t>(*p - '0'); ++p; }
    return v;
}

/// "123.4" -> 123.4 without strtof (the watch's libc is minimal).
float toFixed(const std::string& f)
{
    const char* p = f.c_str();
    float v = static_cast<float>(takeUint(p));
    if (*p == '.') {
        ++p;
        float scale = 0.1f;
        while (*p >= '0' && *p <= '9') { v += scale * static_cast<float>(*p - '0'); scale *= 0.1f; ++p; }
    }
    return v;
}

uint32_t toUint(const std::string& f)
{
    const char* p = f.c_str();
    return takeUint(p);
}
} // namespace

bool HockeyLog::parseGame(const std::string& line, ActivitySummary& s, GameWhen& when)
{
    std::vector<std::string> f;
    size_t start = 0;
    while (start <= line.size()) {
        size_t comma = line.find(',', start);
        if (comma == std::string::npos) { comma = line.size(); }
        f.push_back(line.substr(start, comma - start));
        start = comma + 1;
    }
    if (f.size() < 17 || f[0].size() < 10 || f[1].size() < 5) { return false; }

    const char* d = f[0].c_str();
    when.year  = static_cast<int>(takeUint(d)); if (*d == '-') ++d;
    when.month = static_cast<int>(takeUint(d)); if (*d == '-') ++d;
    when.day   = static_cast<int>(takeUint(d));
    const char* t = f[1].c_str();
    when.hour   = static_cast<int>(takeUint(t)); if (*t == ':') ++t;
    when.minute = static_cast<int>(takeUint(t));
    if (when.year < 2000 || when.month < 1 || when.month > 12) { return false; }

    s = ActivitySummary{};
    s.time            = static_cast<time_t>(toUint(f[2]));
    s.shifts          = static_cast<uint16_t>(toUint(f[4]));
    s.iceTimeSec      = toUint(f[5]);
    s.avgShiftSec     = static_cast<uint16_t>(toUint(f[6]));
    s.longestShiftSec = static_cast<uint16_t>(toUint(f[7]));
    s.falls           = static_cast<uint16_t>(toUint(f[8]));
    s.hits            = static_cast<uint16_t>(toUint(f[9]));
    s.hrAvg           = static_cast<float>(toUint(f[10]));
    s.hrMax           = static_cast<float>(toUint(f[11]));
    s.maxShiftPeakHr  = static_cast<uint8_t>(toUint(f[12]));
    s.avgRecoveryBpm  = static_cast<uint8_t>(toUint(f[13]));
    s.distance        = toFixed(f[14]);
    s.speedMax        = toFixed(f[15]) / 3.6f;
    s.calories        = static_cast<float>(toUint(f[16]));
    if (f.size() > 17) { s.shots = static_cast<uint16_t>(toUint(f[17])); }
    if (f.size() > 18 && !f[18].empty()) {
        const char* p = f[18].c_str();
        while (*p) {
            PeriodSummary ps{};
            ps.duration = static_cast<time_t>(takeUint(p)); if (*p == '/') ++p;
            ps.shifts   = static_cast<uint16_t>(takeUint(p)); if (*p == '/') ++p;
            ps.iceTimeSec = takeUint(p);
            s.periods.push_back(ps);
            if (*p != ';') { break; }
            ++p;
        }
    }
    return true;
}

bool HockeyLog::loadGames(std::vector<std::string>& lines, size_t maxGames)
{
    lines.clear();
    std::string all;
    if (!readAll(kGamesFile, all, 32u * 1024u)) { return false; }

    // Walk lines from the end: newest first.
    size_t end = all.size();
    while (end > 0 && lines.size() < maxGames) {
        while (end > 0 && (all[end - 1] == '\n' || all[end - 1] == '\r')) { --end; }
        if (end == 0) { break; }
        size_t begin = all.rfind('\n', end - 1);
        begin = begin == std::string::npos ? 0 : begin + 1;
        std::string line = all.substr(begin, end - begin);
        if (line.compare(0, 5, "date,") != 0 && line.size() > 16) {
            lines.push_back(line);
        }
        end = begin;
    }
    return true;
}

bool HockeyLog::readAll(const char* path, std::string& out, size_t maxBytes, bool* cut)
{
    out.clear();
    if (cut) { *cut = false; }
    if (!mFs.exist(path)) { return false; }
    std::unique_ptr<SDK::Interface::IFile> file = mFs.file(path);
    if (!file || !file->open(false, false)) { return false; }
    const size_t size = file->size();
    // Too big: only the end (whole lines from there on).
    size_t from = size > maxBytes ? size - maxBytes : 0;
    if (cut) { *cut = from > 0; }
    bool ok = file->seek(from);
    out.resize(size - from);
    size_t got = 0;
    ok = ok && (out.empty() || file->read(&out[0], out.size(), got));
    out.resize(got);
    file->close();
    if (ok && from > 0) {
        const size_t nl = out.find('\n');
        out.erase(0, nl == std::string::npos ? out.size() : nl + 1);
    }
    return ok;
}

void HockeyLog::upgradeHeader(const char* path, const char* header)
{
    std::string all;
    bool cut = false;
    if (!readAll(path, all, 256u * 1024u, &cut) || cut) { return; }   // never rewrite a partial read
    const size_t nl = all.find('\n');
    const std::string first = all.substr(0, nl == std::string::npos ? all.size() : nl + 1);
    if (first == header || first.compare(0, 5, "date,") != 0) { return; }

    // Rewrite with the new header; older lines keep their fewer columns.
    std::string rest = nl == std::string::npos ? std::string() : all.substr(nl + 1);
    std::unique_ptr<SDK::Interface::IFile> file = mFs.file(path);
    if (!file || !file->open(true, true)) { return; }
    size_t w = 0;
    file->write(header, strlen(header), w);
    if (!rest.empty()) { file->write(rest.data(), rest.size(), w); }
    file->flush();
    file->close();
}

bool HockeyLog::appendImpact(const HockeyDetector::ImpactInfo& i, uint32_t sessionUtc,
                             uint32_t sessionSec)
{
    static const char kHeader[] =
        "game_utc,game_s,kind,peak_g,pre_gyro_dps,free_fall_ms,still_ms,"
        "orient_held_ms,max_orient_deg,where,spike_ms,hr\n";

    char peak[16];
    fixed(peak, sizeof(peak), i.peakG, 2);

    char line[160];
    snprintf(line, sizeof(line), "%lu,%lu,%s,%s,%u,%u,%u,%u,%u,%s,%u,%u\n",
             static_cast<unsigned long>(sessionUtc),
             static_cast<unsigned long>(sessionSec),
             kindName(i.kind), peak,
             static_cast<unsigned>(i.preGyroDps + 0.5f),
             static_cast<unsigned>(i.freeFallMs),
             static_cast<unsigned>(i.stillMs),
             static_cast<unsigned>(i.orientHeldMs),
             static_cast<unsigned>(i.maxOrientDeg + 0.5f),
             whereName(i.where),
             static_cast<unsigned>(i.spikeMs),
             static_cast<unsigned>(i.hr));
    return append(kImpactsFile, kHeader, line);
}

bool HockeyLog::appendShift(const HockeyDetector::ShiftInfo& s, uint32_t sessionUtc, uint32_t startSec)
{
    static const char kHeader[] = "game_utc,start_s,end_s,duration_s,avg_hr,peak_hr\n";
    char line[80];
    snprintf(line, sizeof(line), "%lu,%lu,%lu,%u,%u,%u\n",
             static_cast<unsigned long>(sessionUtc),
             static_cast<unsigned long>(startSec),
             static_cast<unsigned long>(startSec + s.durationSec),
             static_cast<unsigned>(s.durationSec),
             static_cast<unsigned>(s.avgHr),
             static_cast<unsigned>(s.peakHr));
    return append(kShiftsFile, kHeader, line);
}

bool HockeyLog::append(const char* path, const char* header, const char* line)
{
    const bool isNew = !mFs.exist(path);

    std::unique_ptr<SDK::Interface::IFile> file = mFs.file(path);
    if (!file || !file->open(true, false)) {
        return false;
    }

    bool ok = file->seek(file->size());
    size_t written = 0;
    if (ok && isNew) {
        ok = file->write(header, strlen(header), written) && written == strlen(header);
    }
    if (ok) {
        ok = file->write(line, strlen(line), written) && written == strlen(line);
    }
    ok = file->flush() && ok;
    ok = file->close() && ok;
    return ok;
}
