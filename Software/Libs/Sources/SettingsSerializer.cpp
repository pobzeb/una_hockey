/**
 ******************************************************************************
 * @file    SettingsSerializer.cpp
 * @date    08-04-2025
 * @author  Denys Saienko <denys.saienko@droid-technologies.com>
 * @brief   Serializes/Deserializes settings to a file.
 ******************************************************************************
 *
 ******************************************************************************
 */
#include "SettingsSerializer.hpp"

#include <cassert>

#include "SDK/JSON/JsonStreamWriter.hpp"
#include "SDK/JSON/JsonStreamReader.hpp"

#define LOG_MODULE_PRX      "SettingsSerializer"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"


SettingsSerializer::SettingsSerializer(const SDK::Kernel& kernel,
    const char *pathToFile) :
    mKernel(kernel), mPath(pathToFile)
{
    assert(pathToFile != nullptr);
}

bool SettingsSerializer::save(const Settings &settings)
{
    const char *slash = strrchr(mPath, '/');
    if (slash) {
        char buff[SDK::Interface::IFileSystem::skMaxPathLen] { };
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

    writer.add("version",        settings.version);
    writer.add("phone_notif_en", settings.phoneNotifEn);
    writer.add("shift_alert_sec", static_cast<uint32_t>(Settings::ShiftAlert::toSeconds(settings.shiftAlertId)));
    writer.add("impact_log_en",  settings.impactLogEn);
    writer.add("break_alert_min", static_cast<uint32_t>(Settings::BreakAlert::toMinutes(settings.breakAlertId)));
    writer.endMap();

    file->flush();
    file->close();

    return true;
}

bool SettingsSerializer::load(Settings &settings)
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

    reader.get("version",        settings.version);
    reader.get("phone_notif_en", settings.phoneNotifEn);
    reader.get("impact_log_en",  settings.impactLogEn);
    uint32_t alertSec = 0;
    uint8_t  alertId  = 0;
    if (reader.get("shift_alert_sec", alertSec)) {
        settings.shiftAlertId = Settings::ShiftAlert::fromSeconds(static_cast<uint16_t>(alertSec));
    } else if (reader.get("shift_alert_id", alertId)) {
        // Version 1 saved the option's index: off, 30, 45, 60, 90 s.
        static constexpr uint16_t kV1Seconds[] = { 0, 30, 45, 60, 90 };
        settings.shiftAlertId = alertId < sizeof(kV1Seconds) / sizeof(kV1Seconds[0])
            ? Settings::ShiftAlert::fromSeconds(kV1Seconds[alertId])
            : Settings::ShiftAlert::ID_DEFAULT;
    } else {
        settings.shiftAlertId = Settings::ShiftAlert::ID_DEFAULT;
    }
    uint32_t breakMin = 0;
    settings.breakAlertId = reader.get("break_alert_min", breakMin)
        ? Settings::BreakAlert::fromMinutes(breakMin)
        : Settings::BreakAlert::ID_DEFAULT;
    settings.version = Settings::kVersion;

    delete[] buffer;

    return true;
}
