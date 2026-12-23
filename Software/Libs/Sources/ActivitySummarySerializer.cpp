/**
 ******************************************************************************
 * @file    ActivitySummarySerializer.cpp
 * @date    08-04-2025
 * @author  Denys Saienko <denys.saienko@droid-technologies.com>
 * @brief   Serializes/Deserializes summary data to a file.
 ******************************************************************************
 *
 ******************************************************************************
 */

#include "ActivitySummarySerializer.hpp"

#include <cassert>
#include <cinttypes>
#include <cstdlib>

#include "SDK/JSON/JsonStreamWriter.hpp"
#include "SDK/JSON/JsonStreamReader.hpp"

#define LOG_MODULE_PRX      "ActivitySummarySerializer"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"

ActivitySummarySerializer::ActivitySummarySerializer(const SDK::Kernel& kernel,
    const char* pathToFile) :
    mKernel(kernel), mPath(pathToFile)
{
    assert(pathToFile != nullptr);
}

bool ActivitySummarySerializer::save(const ActivitySummary& summary)
{
    const char* slash = strrchr(mPath, '/');
    if (slash) {
        char buff[SDK::Interface::IFileSystem::skMaxPathLen]{ };
        snprintf(buff, sizeof(buff), "%.*s", static_cast<int>(slash - mPath), mPath);
        // Create dir
        if (!mKernel.fs.mkdir(buff)) {
            return false;
        }
    }

    std::unique_ptr<SDK::Interface::IFile> file = mKernel.fs.file(mPath);

    if (!file) {
        return false;
    }

    if (!file->open(true, true)) {
        file.reset();
        return false;
    }

    SDK::JsonStreamWriter writer(file.get());

    writer.startMap();

    writer.add("utc", static_cast<uint32_t>(summary.utc));
    writer.add("time", static_cast<uint32_t>(summary.time));
    writer.add("distance", summary.distance);
    writer.add("speed_max", summary.speedMax);
    writer.add("hr_max", summary.hrMax);
    writer.add("hr_avg", summary.hrAvg);
    writer.add("calories", summary.calories);
    writer.add("shifts", static_cast<uint32_t>(summary.shifts));
    writer.add("ice_time", summary.iceTimeSec);
    writer.add("longest_shift", static_cast<uint32_t>(summary.longestShiftSec));
    writer.add("avg_shift", static_cast<uint32_t>(summary.avgShiftSec));
    writer.add("falls", static_cast<uint32_t>(summary.falls));
    writer.add("hits", static_cast<uint32_t>(summary.hits));
    writer.add("shots", static_cast<uint32_t>(summary.shots));
    writer.add("avg_recovery", static_cast<uint32_t>(summary.avgRecoveryBpm));
    writer.add("max_shift_hr", static_cast<uint32_t>(summary.maxShiftPeakHr));

    writer.add("period_count", static_cast<uint32_t>(summary.periods.size()));
    writer.startArray("periods");
    for (const PeriodSummary& p : summary.periods) {
        writer.startMap();
        writer.add("dur",    static_cast<uint32_t>(p.duration));
        writer.add("shifts", static_cast<uint32_t>(p.shifts));
        writer.add("ice",    p.iceTimeSec);
        writer.endMap();
    }
    writer.endArray();

    writer.endMap();

    file->flush();
    file->close();

    return true;
}

bool ActivitySummarySerializer::load(ActivitySummary& summary)
{
    std::unique_ptr<SDK::Interface::IFile> file = mKernel.fs.file(mPath);

    if (!file) {
        return false;
    }

    if (!file->exist()) {
        file.reset();
        return false;
    }

    if (!file->open(false, false)) {
        file.reset();
        return false;
    }

    size_t fileSize = file->size();
    if (fileSize == 0) { // Check for adequate size
        file->close();
        file.reset();
        return false;
    }

    char* buffer = new (std::nothrow)char[fileSize];
    if (buffer == nullptr) {
        file->close();
        file.reset();
        return false;
    }

    size_t read = 0;
    bool status = file->read(buffer, fileSize, read) && (read == fileSize);

    file->close();
    file.reset();

    if (!status) {
        delete[] buffer;
        return false;
    }

    SDK::JsonStreamReader reader(buffer, fileSize);

    if (!reader.validate()) {
        LOG_ERROR("JSON is invalid\n");
        delete[] buffer;
        return false;
    }

    // If any fields are missing, just ignore it.

#if defined(SIMULATOR)
#if defined(_USE_32BIT_TIME_T)
    uint32_t tmp = 0;
#else
    uint64_t tmp = 0;
#endif
    // get() leaves its output alone when the key is missing, so assign only
    // on success: a missing "utc" must not inherit "time".
    if (reader.get("time", tmp)) {
        summary.time = static_cast<time_t>(tmp);
    }
    if (reader.get("utc", tmp)) {
        summary.utc = static_cast<time_t>(tmp);
    }
#else
    reader.get("time", summary.time);
    reader.get("utc", summary.utc);
#endif
    auto getU16 = [&reader](const char* key, uint16_t& out) {
        uint32_t v = 0;
        if (reader.get(key, v)) { out = static_cast<uint16_t>(v > 0xFFFFu ? 0xFFFFu : v); }
    };
    auto getU8 = [&reader](const char* key, uint8_t& out) {
        uint32_t v = 0;
        if (reader.get(key, v)) { out = static_cast<uint8_t>(v > 0xFFu ? 0xFFu : v); }
    };

    reader.get("distance", summary.distance);
    reader.get("speed_max", summary.speedMax);
    reader.get("hr_max", summary.hrMax);
    reader.get("hr_avg", summary.hrAvg);
    summary.calories = 0.0f;
    reader.get("calories", summary.calories);
    getU16("shifts", summary.shifts);
    reader.get("ice_time", summary.iceTimeSec);
    getU16("longest_shift", summary.longestShiftSec);
    getU16("avg_shift", summary.avgShiftSec);
    getU16("falls", summary.falls);
    getU16("hits", summary.hits);
    summary.shots = 0;
    getU16("shots", summary.shots);
    getU8("avg_recovery", summary.avgRecoveryBpm);
    getU8("max_shift_hr", summary.maxShiftPeakHr);

    // Periods
    uint32_t count = 0;
    reader.get("period_count", count);
    if (count > 16) { count = 16; }
    summary.periods.clear();
    summary.periods.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        char query[32];
        PeriodSummary p{};

        uint32_t v = 0;
        snprintf(query, sizeof(query), "periods[%" PRIu32 "].dur", i);
        reader.get(query, v);
        p.duration = static_cast<time_t>(v);

        v = 0;
        snprintf(query, sizeof(query), "periods[%" PRIu32 "].shifts", i);
        reader.get(query, v);
        p.shifts = static_cast<uint16_t>(v);

        snprintf(query, sizeof(query), "periods[%" PRIu32 "].ice", i);
        reader.get(query, p.iceTimeSec);

        summary.periods.push_back(p);
    }

    delete[] buffer;

    return true;
}
