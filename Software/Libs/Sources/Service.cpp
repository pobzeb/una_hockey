/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   The Hockey service process.
 *
 * Derived from the UNA SDK's Run (RunLVGL) example service: the session
 * lifecycle, sensor handling and FIT recording are the Run app's; intervals,
 * structured workouts, pace alerts, auto-laps and stride calibration are
 * gone, and HockeyDetector turns the motion sensor into shifts, falls and
 * hits. The lap button ends a period.
 ******************************************************************************
 */

#include "Service.hpp"

#include <algorithm>
#include <ctime>
#include <cmath>
#include <memory>
#include <cstring>
#include <utility>

#include "Settings.hpp"
#include "ActivitySummary.hpp"
#include "Track.hpp"
#include "SDK/Tools/FirmwareVersion.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/Messages/AccessoryMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/Timer/Timer.hpp"

#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsLocation.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsSpeed.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsDistance.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserPressure.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateEx.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryMetrics.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserWristMotion.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserFusion.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace {

// Average speed per the FIT definition: total distance / active timer time.
static float speedFromTotals(float distanceM, float activeTimeS)
{
    return (activeTimeS > 0.0f) ? (distanceM / activeTimeS) : 0.0f;
}

} // namespace

Service::Service(SDK::Kernel &kernel)
        : mKernel(kernel)
        , mGuiStarted(false)
        , mSettings{}
        , mSettingsSerializer(mKernel, "settings.json")
        , mSummary{}
        , mActivitySummarySerializer(mKernel, "Activity/summary.json")
        , mActivityWriter(mKernel, "Activity")
        , mLog(mKernel.fs)
        , mSensorGpsLocation(SDK::Sensor::Type::GPS_LOCATION, skSamplePeriod, skSampleLatency)
        , mSensorGpsSpeed(SDK::Sensor::Type::GPS_SPEED, skSamplePeriod, skSampleLatency)
        , mSensorGpsDistance(SDK::Sensor::Type::GPS_DISTANCE, skSamplePeriod, skSampleLatency)
        , mSensorPressure(SDK::Sensor::Type::PRESSURE, skSamplePeriod, skSampleLatency)
        , mSensorHr(SDK::Sensor::Type::HEART_RATE_EX, skSamplePeriod, skSampleLatency)
        , mSensorBatteryLevel(SDK::Sensor::Type::BATTERY_LEVEL)
        , mSensorBatteryMetrics(SDK::Sensor::Type::BATTERY_METRICS, skSamplePeriod, skSampleLatency)
        , mSensorWristMotion(SDK::Sensor::Type::WRIST_MOTION)
        , mSensorFusion(SDK::Sensor::Type::FUSION, 1000.0f / skFusionSampleRateHz, 200)
        , mTimeTracker(kernel.sys)
        , mAltitudeFilter(0.8f)
        , mAltitudeCounter()
        , mBatterySoc(kernel.sys)
        , mBatteryVoltage(kernel.sys)
{
    mTimeCounter.init();
    mDistanceCounter.init();
    mSpeedCounter.init(0.5f, 20.0f);   // skating: up to ~70 km/h is plenty
    mHrCounter.init(20.0f, 300.0f);
    mAltitudeCounter.init(2.0f);

    mDetector.setListener(this);
}

Service::~Service()
{
    disconnect();   // Cleanup resources
}

void Service::run()
{
    LOG_INFO("Started\n");

    mTimeTracker.init();

    if (!mSettingsSerializer.load(mSettings)) {
        LOG_WARNING("Failed to load settings\n");
    }

    if (!mActivitySummarySerializer.load(mSummary)) {
        LOG_WARNING("Failed to load activity summary\n");
    }

    // Recover any activity a previous boot left unfinished (power loss /
    // crash mid-recording), before any new track can start.
    if (mActivityWriter.recoverInterrupted()) {
        LOG_INFO("Recovered an interrupted activity\n");
        notifyNewActivity();
    }

    SDK::Timer guiInitTimeout(TIMER_SECONDS(5));
    guiInitTimeout.start();

    bool firstFix = false;

    std::time_t processedUtc = 0;

    while (true) {
        SDK::MessageBase *msg;
        if (mKernel.comm.getMessage(msg, 500)) {
            switch (msg->getType()) {

                // Kernel messages
                case SDK::MessageType::COMMAND_APP_STOP:
                    LOG_INFO("Force exit from the application\n");
                    disconnect();
                    if (mTrackState != Track::State::INACTIVE) {
                        stopTrack(false);
                    }
                    // We must release message because this is the last event.
                    mKernel.comm.releaseMessage(msg);
                    return;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                    LOG_INFO("GUI is now running\n");
                    onStartGUI();
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                    LOG_INFO("GUI has stopped\n");
                    onStopGUI();
                    break;

                // Custom messages
                case CustomMessage::SETTINGS_SAVE:
                    handleEvent(*static_cast<CustomMessage::SettingsSave*>(msg));
                    break;

                case CustomMessage::TRACK_START:
                    handleEvent(*static_cast<CustomMessage::TrackStart*>(msg));
                    break;

                case CustomMessage::TRACK_STOP:
                    handleEvent(*static_cast<CustomMessage::TrackStop*>(msg));
                    break;

                case CustomMessage::TRACK_PAUSE:
                    handleEvent(*static_cast<CustomMessage::TrackPause*>(msg));
                    break;

                case CustomMessage::TRACK_RESUME:
                    handleEvent(*static_cast<CustomMessage::TrackResume*>(msg));
                    break;

                case CustomMessage::MANUAL_LAP:
                    handleEvent(*static_cast<CustomMessage::ManualLap*>(msg));
                    break;

                case CustomMessage::HISTORY_REQUEST:
                    handleEvent(*static_cast<CustomMessage::HistoryRequest*>(msg));
                    break;

                case CustomMessage::HISTORY_OPEN:
                    handleEvent(*static_cast<CustomMessage::HistoryOpen*>(msg));
                    break;

                // Sensors messages
                case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                    auto event = static_cast<SDK::Message::Sensor::EventData*>(msg);
                    SDK::Sensor::DataBatch batch(event->data, event->count, event->stride);
                    handleSensorsData(event->handle, batch);
                } break;

                // External accessory link status -> forward to GUI for the HR icon.
                case SDK::MessageType::EVENT_ACCESSORY_STATUS: {
                    auto* evt = static_cast<SDK::Message::Accessory::EventStatus*>(msg);
                    LOG_INFO("Accessory status: state %u\n", evt->state);
                    SDK::send_msg<CustomMessage::AccessoryStatusUpd>(mKernel, evt->state, evt->name);
                } break;

                default:
                    break;
            }
            mKernel.comm.releaseMessage(msg);
        }

        // Periodic process
        if (mGuiStarted) {
            std::time_t utc = mTimeTracker.getExpectedUTC();

            if (processedUtc != utc) {
                processedUtc = utc;

                // GPS_LOCATION can lose a connect race at startup; retry until it takes.
                if (mGpsWanted && !mSensorGpsLocation.isConnected()) {
                    connectGps();
                    if (mGpsInitialConnectFailed && mSensorGpsLocation.isConnected()) {
                        mGpsInitialConnectFailed = false;
                        LOG_INFO("GPS location subscription recovered after a lost startup connect\n");
                    }
                }

                std::tm tmNow = mTimeTracker.getLocalTime(std::time(nullptr));
                SDK::send_msg<CustomMessage::Time>(mKernel, tmNow);

                SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));

                if (mPreviousGpsFixState != mGps.fix) {
                    mPreviousGpsFixState = mGps.fix;

                    // Indoors there is never a fix: the first one is only
                    // announced while no game is going, so an outdoor rink
                    // gets the cue and a game is never interrupted by it.
                    if (!firstFix && mTrackState == Track::State::INACTIVE) {
                        notifyFirstFix();
                    }
                    firstFix = true;
                    SDK::send_msg<CustomMessage::GpsFix>(mKernel, mGps.fix);
                }

                if (mTrackState != Track::State::INACTIVE) {
                    mTimeCounter.add(utc);
                    processTrack();
                }
            }
        } else {
            if (guiInitTimeout.expired()) {
                LOG_INFO("No activities, exiting service\n");
                return; // Exit app
            }
        }
    }
}

void Service::connectGps()
{
    if (!mSensorGpsLocation.isConnected()) {
        mSensorGpsLocation.connect();
    }
}

void Service::connectSensors()
{
    // Idempotent: connect only sensors not already connected, so a subscribe
    // that lost the ack race at track start is retried from processTrack().
    if (!mSensorBatteryLevel.isConnected())   { mSensorBatteryLevel.connect(); }
    if (!mSensorBatteryMetrics.isConnected()) { mSensorBatteryMetrics.connect(); }
    if (!mSensorGpsSpeed.isConnected())       { mSensorGpsSpeed.connect(); }
    if (!mSensorGpsDistance.isConnected())    { mSensorGpsDistance.connect(); }
    if (!mSensorPressure.isConnected())       { mSensorPressure.connect(); }
    if (!mSensorHr.isConnected())             { mSensorHr.connect(); }
    if (!mSensorFusion.isConnected())         { mSensorFusion.connect(); }

    mIsSensorsConnected = true;
}

void Service::disconnect()
{
    if (mIsSensorsConnected) {
        mSensorFusion.disconnect();
        mSensorHr.disconnect();
        mSensorPressure.disconnect();
        mSensorGpsSpeed.disconnect();
        mSensorGpsDistance.disconnect();
        mSensorBatteryLevel.disconnect();
        mSensorBatteryMetrics.disconnect();

        mIsSensorsConnected = false;
    }

    // GPS is no longer wanted: the run() retry must not re-wake it.
    mGpsWanted = false;
    mSensorGpsLocation.disconnect();
}

void Service::handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data)
{
    if (mSensorGpsLocation.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsLocation parser(data[0]);
        if (parser.isDataValid()) {
            mGps.timestamp = parser.getTimestamp();
            mGps.fix = parser.isCoordinatesValid();
            if (mGps.fix) {
                parser.getCoordinates(mGps.latitude, mGps.longitude, mGps.altitude);
            }
        }
    } else if (mSensorGpsSpeed.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsSpeed parser(data[0]);
        if (parser.isDataValid()) {
            mGpsSpeedMs    = parser.getSpeed();
            mGpsSpeedValid = parser.isSpeedValid() && !parser.isDeadReckoning();
        }
    } else if (mSensorGpsDistance.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsDistance parser(data[0]);
        if (parser.isDataValid()) {
            mDistanceCounter.add(parser.getDistance());
        }
    } else if (mSensorPressure.matchesDriver(handle)) {
        SDK::SensorDataParser::Pressure parser(data[0]);
        if (parser.isDataValid()) {
            if (!mAltitudeCounter.isValid()) {
                mSeaLevelPressure = parser.getP0();
            }
            float altitude = parser.getAltitude(parser.getPressure(), mSeaLevelPressure);
            mAltitudeCounter.add(mAltitudeFilter.execute(altitude));
        }
    } else if (mSensorHr.matchesDriver(handle)) {
        SDK::SensorDataParser::HeartRateEx parser(data[0]);
        if (parser.isDataValid()) {
            mHrCounter.add(parser.getBpm());
            mTrackData.hrTrustLevel = parser.getTrustLevel();
            mHrSource      = static_cast<uint8_t>(parser.getSource());
            mHrOpticalBpm  = static_cast<uint8_t>(parser.getOpticalBpm());
            mHrExternalBpm = static_cast<uint8_t>(parser.getExternalBpm());
        }
    } else if (mSensorBatteryLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel parser(data[0]);
        if (parser.isDataValid()) {
            mBatterySoc.set(parser.getCharge());
        }
    } else if (mSensorBatteryMetrics.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryMetrics parser(data[0]);
        if (parser.isDataValid()) {
            mBatteryVoltage.set(parser.getVoltage());
        }
    } else if (mSensorWristMotion.matchesDriver(handle)) {
        SDK::SensorDataParser::WristMotion parser(data[0]);
        if (parser.isDataValid()) {
            backlightOn();
        }
    } else if (mSensorFusion.matchesDriver(handle)) {
        // Only an active game is analysed: a pause (intermission) is not
        // bench time and its movement is not a shift.
        if (mTrackState != Track::State::ACTIVE) {
            return;
        }
        for (uint16_t i = 0; i < data.size(); i++) {
            SDK::SensorDataParser::Fusion parser(data[i]);
            if (!parser.isDataValid()) {
                continue;
            }
            SDK::SensorDataParser::Fusion::Data s{};
            if (!parser.getData(s)) {
                continue;
            }
            const uint32_t ts = parser.getTimestamp();
            if (mLastSampleMs != 0 && static_cast<int32_t>(ts - mLastSampleMs) <= 0) {
                continue;   // out of order or repeated
            }
            mLastSampleMs = ts;
            mDetector.addSample(s.accel.x, s.accel.y, s.accel.z,
                                s.gyro.x, s.gyro.y, s.gyro.z, ts);
        }
    }
}

void Service::onStartGUI()
{
    mGuiStarted = true;

    setCapabilities();
    requestAccessoryPrepare();   // pre-warm external HR while on the start screen

    // GPS stays wanted from the start screen until the game ends, for
    // outdoor rinks. Indoors it simply never gets a fix.
    mGpsWanted = true;
    connectGps();
    mGpsInitialConnectFailed = !mSensorGpsLocation.isConnected();
    if (mGpsInitialConnectFailed) {
        LOG_WARNING("GPS location subscribe lost the startup race; will retry\n");
    }

    mSensorWristMotion.connect();

    sendInitialInfoToGui();
}

void Service::onStopGUI()
{
    mGuiStarted = false;

    requestAccessoryRelease();
    mSensorWristMotion.disconnect();
}

void Service::handleEvent(const CustomMessage::TrackStart& /*event*/)
{
    // Synchronize the time: the track has not started and GPS may have
    // updated the clock.
    mTimeTracker.init();
    startTrack(mTimeTracker.getExpectedUTC());
}

void Service::handleEvent(const CustomMessage::TrackStop& event)
{
    stopTrack(event.discard);
}

void Service::handleEvent(const CustomMessage::SettingsSave& event)
{
    bool updCaps = mSettings.phoneNotifEn != event.settings.phoneNotifEn;
    mSettings = event.settings;
    mSettingsSerializer.save(event.settings);

    if (updCaps) {
        setCapabilities();
    }
}

void Service::handleEvent(const CustomMessage::TrackPause& /*event*/)
{
    pauseTrack(true);
}

void Service::handleEvent(const CustomMessage::TrackResume& /*event*/)
{
    pauseTrack(false);
}

void Service::handleEvent(const CustomMessage::ManualLap& /*event*/)
{
    // End the period. Allowed while paused (the usual way: pause at the
    // buzzer, end the period from the pause menu); an empty period is not
    // recorded.
    if (mTrackState == Track::State::INACTIVE || !mLapNotEmpty) {
        return;
    }
    savePeriod(SDK::Fit::LapTrigger::Manual);
    const PeriodSummary& p = mSummary.periods.back();
    SDK::send_msg<CustomMessage::LapEnded>(mKernel, mTrackData.periodNum,
                                           static_cast<uint32_t>(p.duration), p.shifts);
    notifyLapEnd();
}

void Service::setCapabilities()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::RequestSetCapabilities>();
    if (msg) {
        msg->enPhoneNotification = mSettings.phoneNotifEn;
        msg->enUsbChargingScreen = false;
        msg->enMusicControl = false;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryPrepare()
{
    // Pre-acquire an external HR strap. No-op unless external HR is enabled
    // in the watch's settings.
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestPrepare>();
    if (msg) {
        msg->kinds = SDK::Accessory::Kind::HRM;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryRelease()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestRelease>();
    if (msg) {
        msg->kinds = 0;   // release everything we acquired
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::notifyFirstFix()
{
    // A click and the backlight only: no beep for GPS.
    backlightOn();
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::STRONG_CLICK_100);
}

void Service::notifyLapEnd()
{
    backlightOn();
    playBuzzerPattern(150, 3);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100);
}

void Service::notifyNewActivity()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::CommandAppNewActivity>();
    if (msg) {
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::backlightOn(uint32_t timeoutMs)
{
    auto bl = SDK::make_msg<SDK::Message::RequestBacklightSet>(mKernel);
    if (bl) {
        bl->brightness       = 100;
        bl->autoOffTimeoutMs = timeoutMs;
        bl.send();
    }
}

void Service::playBuzzerPattern(uint16_t beepMs, uint8_t count, uint16_t silenceMs, uint8_t volume)
{
    if (count == 0) {
        return;
    }

    // N beeps need 2*N-1 notes (beeps + silences between them).
    const uint8_t maxCount = (SDK::Message::RequestBuzzerPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].volume = volume;
            msg->notes[n].time = beepMs;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].volume = 0;
                msg->notes[n].time = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count, uint16_t silenceMs)
{
    if (count == 0) {
        return;
    }

    const uint8_t maxCount = (SDK::Message::RequestVibroPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestVibroPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].effect = static_cast<uint8_t>(effect);
            msg->notes[n].pause = 0;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].effect = static_cast<uint8_t>(SDK::Message::RequestVibroPlay::Effect::NO_EFFECT);
                msg->notes[n].pause = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

bool Service::hasTrustedHr() const
{
    return mHrCounter.getCurrent() > 20 && mTrackData.hrTrustLevel >= 1 && mTrackData.hrTrustLevel <= 3;
}

ActivityWriter::RecordData Service::prepareRecordData()
{
    ActivityWriter::RecordData fitRecord{};

    fitRecord.timestamp = mTimeCounter.getCurrent();

    fitRecord.set(ActivityWriter::RecordData::Field::COORDS, mGps.fix);
    fitRecord.latitude  = mGps.latitude;
    fitRecord.longitude = mGps.longitude;

    fitRecord.set(ActivityWriter::RecordData::Field::SPEED, mGps.fix && mGpsSpeedValid);
    fitRecord.speed = mGpsSpeedMs;

    fitRecord.set(ActivityWriter::RecordData::Field::ALTITUDE, mAltitudeCounter.isValid());
    fitRecord.altitude = mAltitudeCounter.getCurrent();

    const bool hasHeartRate = hasTrustedHr();
    fitRecord.set(ActivityWriter::RecordData::Field::HEART_RATE, hasHeartRate);
    fitRecord.heartRate     = mHrCounter.getCurrent();
    fitRecord.hrSource      = hasHeartRate ? mHrSource : 0;
    fitRecord.hrOpticalBpm  = mHrOpticalBpm;
    fitRecord.hrExternalBpm = mHrExternalBpm;

    // Both samples must be checked every call; evaluate separately to avoid short-circuit.
    const bool socReady     = mBatterySoc.isDue();
    const bool voltReady    = mBatteryVoltage.isDue();
    const bool batteryReady = socReady && voltReady;
    if (batteryReady) {
        mBatterySoc.consume();
        mBatteryVoltage.consume();
    }
    fitRecord.set(ActivityWriter::RecordData::Field::BATTERY, batteryReady);
    fitRecord.batteryLevel   = static_cast<uint8_t>(mBatterySoc.get());
    fitRecord.batteryVoltage = static_cast<uint16_t>(mBatteryVoltage.get() * 1000);

    return fitRecord;
}

void Service::sendInitialInfoToGui()
{
    uint8_t hrThresholds[CustomMessage::kHrThresholdsCount];
    memcpy(hrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(hrThresholds));

    if (auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel)) {
        if (msg.send(100) && msg.ok()) {
            mIsImperial = msg->imperialUnits;
            mTimeFormat12h = msg->timeFormat;
            if (msg->weightKg > 0.0f) {
                mWeightKg = msg->weightKg;
            }

            if (msg->heartRateCount > CustomMessage::kHrThresholdsCount) {
                msg->heartRateCount = CustomMessage::kHrThresholdsCount;
            }

            if (msg->heartRateCount > 0) {
                uint8_t i = 0;
                for (; i < msg->heartRateCount; ++i) {
                    hrThresholds[i] = msg->heartRateTh[i];
                }
                for (; i < CustomMessage::kHrThresholdsCount; ++i) {
                    hrThresholds[i] = (i > 0) ? hrThresholds[i - 1] + 20
                                              : CustomMessage::kHrThresholdsDefault[0];
                }
            }
        }
    }

    memcpy(mHrThresholds, hrThresholds, sizeof(mHrThresholds));
    SDK::send_msg<CustomMessage::SettingsUpd>(mKernel, mSettings, mIsImperial, mTimeFormat12h, hrThresholds, CustomMessage::kHrThresholdsCount);
    SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
    SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));
}

void Service::startTrack(std::time_t utc)
{
    mTrackData = {};
    mBreakReminded = false;
    mActiveSec     = 0;
    mGpsSec        = 0;
    if (mHrThresholds[0] == 0) {   // No settings reply yet
        memcpy(mHrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(mHrThresholds));
    }

    mTimeCounter.reset();
    mTimeCounter.add(utc);

    mDistanceCounter.reset();
    mSpeedCounter.reset();
    mHrCounter.reset();
    mHrSource = 0;
    mHrOpticalBpm = 0;
    mHrExternalBpm = 0;
    mAltitudeFilter.reset();
    mAltitudeCounter.reset();
    mBatterySoc.reset(skBatteryLogPeriodMs);
    mBatteryVoltage.reset(skBatteryLogPeriodMs);
    mGps.reset();
    mGpsSpeedValid = false;

    mSessionNotEmpty = false;
    mLapNotEmpty     = false;

    mDetector.reset();
    mSessionStartUtc   = utc;
    mPeriodStartShifts = 0;
    mPeriodStartIceSec = 0;
    mShiftAlertPlayed  = false;
    mLastSampleMs      = 0;

    mSummary = ActivitySummary{};
    mSummary.periods.reserve(skPeriodReserve);

    connectSensors();

    ActivityWriter::AppInfo info{};
    info.timestamp  = utc;
    info.appVersion = SDK::ParseVersion(BUILD_VERSION).u32;
    info.devID      = DEV_ID;
    info.appID      = APP_ID;
    mActivityWriter.start(info);

    mTrackState = Track::State::ACTIVE;

    SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);
}

void Service::updateHockeyData()
{
    const HockeyDetector::Stats& st = mDetector.getStats();
    mTrackData.onIce           = st.onIce;
    mTrackData.stateSec        = mLastSampleMs ? mDetector.currentStateSec(mLastSampleMs) : 0;
    mTrackData.shiftCount      = st.shiftCount;
    mTrackData.periodShifts    = static_cast<uint16_t>(st.shiftCount - mPeriodStartShifts);
    mTrackData.iceTimeSec      = mLastSampleMs ? mDetector.iceTimeSec(mLastSampleMs) : st.iceTimeSec;
    mTrackData.lastShiftSec    = st.lastShiftSec;
    mTrackData.longestShiftSec = st.longestShiftSec;
    mTrackData.avgShiftSec     = mDetector.averageShiftSec();
    mTrackData.falls           = st.falls;
    mTrackData.hits            = st.hits;
    mTrackData.shots           = st.shots;
    mTrackData.lastShiftPeakHr = st.lastShiftPeakHr;
    mTrackData.lastRecoveryBpm = st.lastRecoveryBpm;
    mTrackData.avgRecoveryBpm  = st.avgRecoveryBpm;
}

void Service::processShiftAlert()
{
    const uint16_t limit = Settings::ShiftAlert::toSeconds(mSettings.shiftAlertId);
    if (limit == 0 || !mTrackData.onIce || mShiftAlertPlayed) {
        return;
    }
    if (mTrackData.stateSec >= limit) {
        mShiftAlertPlayed = true;
        LOG_INFO("Shift alert at %u s\n", static_cast<unsigned>(mTrackData.stateSec));
        backlightOn();
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100, 2, 200);
        playBuzzerPattern(120, 2);
    }
}

void Service::processBreakAlert()
{
    const uint32_t limit = 60u * Settings::BreakAlert::toMinutes(mSettings.breakAlertId);
    // Only after a shift in this period: the wait before the first shift of
    // a period is not an intermission.
    if (limit == 0 || mTrackData.onIce || mBreakReminded || mTrackData.periodShifts == 0 ||
        mTrackData.stateSec < limit) {
        return;
    }
    mBreakReminded = true;
    LOG_INFO("Break alert after %lu s on the bench\n", static_cast<unsigned long>(mTrackData.stateSec));
    backlightOn();
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100, 2, 300);
    SDK::send_msg<CustomMessage::BreakReminder>(mKernel, mTrackData.stateSec);
}

void Service::processTrack()
{
    connectSensors();   // retries a subscription that lost the ack race

    // Time, s
    mTrackData.totalTime  = mTimeCounter.getValueActive();
    mTrackData.periodTime = mTimeCounter.getLapValueActive();

    // GPS (outdoor rinks)
    mTrackData.distance = mDistanceCounter.getValueActive();
    if (mTrackState == Track::State::ACTIVE && mGps.fix && mGpsSpeedValid) {
        mSpeedCounter.add(mGpsSpeedMs);
    }
    mTrackData.speed    = (mGps.fix && mGpsSpeedValid) ? mGpsSpeedMs : 0.0f;
    mTrackData.maxSpeed = mSpeedCounter.getMaximum();

    // HR
    mTrackData.hr       = mHrCounter.getCurrent();
    mTrackData.hrSource = mHrSource;
    mTrackData.avgHR    = mHrCounter.getAverage();
    mTrackData.maxHR    = mHrCounter.getMaximum();

    // Hockey
    if (mTrackState == Track::State::ACTIVE && mLastSampleMs != 0) {
        const uint8_t bpm = hasTrustedHr()
            ? static_cast<uint8_t>(std::min(mHrCounter.getCurrent(), 250.0f)) : 0;
        mDetector.addHeartRate(bpm, mLastSampleMs);
    }
    if (mTrackState == Track::State::ACTIVE) {
        // processTrack() runs once a second.
        const float bpm = hasTrustedHr() ? mHrCounter.getCurrent() : 0.0f;
        mTrackData.calories += Calories::kcalPerSecond(bpm, mHrThresholds,
                                                       CustomMessage::kHrThresholdsCount, mWeightKg);
    }
    updateHockeyData();
    if (mTrackState == Track::State::ACTIVE) {
        processShiftAlert();
        processBreakAlert();
        ++mActiveSec;
        if (mGps.fix && mGpsSpeedValid) {
            ++mGpsSec;
        }
    }

    SDK::send_msg<CustomMessage::TrackDataUpd>(mKernel, mTrackData);

    if (mTrackState == Track::State::ACTIVE) {
        mActivityWriter.addRecord(prepareRecordData());
        mSessionNotEmpty = true;
        mLapNotEmpty     = true;
    }
}

void Service::handleEvent(const CustomMessage::HistoryRequest& /*event*/)
{
    std::vector<std::string> lines;
    mLog.loadGames(lines, CustomMessage::kHistoryMax);

    // Keep only lines that parse, so indexes match HistoryOpen's.
    std::vector<CustomMessage::HistoryEntry> entries;
    for (const std::string& line : lines) {
        ActivitySummary s;
        HockeyLog::GameWhen w;
        if (!HockeyLog::parseGame(line, s, w)) { continue; }
        CustomMessage::HistoryEntry e{};
        e.year   = static_cast<uint16_t>(w.year);
        e.month  = static_cast<uint8_t>(w.month);
        e.day    = static_cast<uint8_t>(w.day);
        e.hour   = static_cast<uint8_t>(w.hour);
        e.minute = static_cast<uint8_t>(w.minute);
        e.durationSec = static_cast<uint16_t>(s.time > 65535 ? 65535 : s.time);
        e.shifts = s.shifts;
        entries.push_back(e);
    }
    LOG_INFO("History: %u games\n", static_cast<unsigned>(entries.size()));

    const uint8_t total = static_cast<uint8_t>(entries.size());
    uint8_t first = 0;
    do {
        auto msg = SDK::make_msg<CustomMessage::HistoryList>(mKernel);
        if (!msg) { return; }
        msg->total = total;
        msg->first = first;
        msg->count = 0;
        while (msg->count < CustomMessage::kHistoryChunk && first + msg->count < total) {
            msg->entries[msg->count] = entries[first + msg->count];
            ++msg->count;
        }
        first = static_cast<uint8_t>(first + msg->count);
        msg.send();
    } while (first < total);
}

void Service::handleEvent(const CustomMessage::HistoryOpen& event)
{
    std::vector<std::string> lines;
    mLog.loadGames(lines, CustomMessage::kHistoryMax);
    uint8_t n = 0;
    for (const std::string& line : lines) {
        HockeyLog::GameWhen w;
        if (!HockeyLog::parseGame(line, mHistorySummary, w)) { continue; }
        if (n++ == event.index) {
            SDK::send_msg<CustomMessage::Summary>(mKernel, &mHistorySummary, true);
            return;
        }
    }
    LOG_WARNING("History: no game %u\n", static_cast<unsigned>(event.index));
}

void Service::onShiftStart(uint32_t startMs)
{
    LOG_INFO("Shift start (%lu)\n", static_cast<unsigned long>(startMs));
    mShiftAlertPlayed = false;
    mBreakReminded    = false;
}

void Service::onShiftEnd(const HockeyDetector::ShiftInfo& shift)
{
    LOG_INFO("Shift end: %u s, HR peak %u avg %u\n", shift.durationSec, shift.peakHr, shift.avgHr);
    mShiftAlertPlayed = false;
    if (mSettings.impactLogEn) {
        mLog.appendShift(shift, static_cast<uint32_t>(mSessionStartUtc), sessionSecAt(shift.startMs));
    }
}

uint32_t Service::sessionSecAt(uint32_t detectorMs) const
{
    // Game seconds now, minus how long ago that detector time was.
    const uint32_t now = static_cast<uint32_t>(mTimeCounter.getValueActive());
    const uint32_t ago = (mDetector.lastSampleMs() - detectorMs) / 1000u;
    return now > ago ? now - ago : 0;
}

void Service::onImpact(const HockeyDetector::ImpactInfo& impact)
{
    LOG_INFO("Impact: %s (%s), %u.%02u g\n", HockeyLog::kindName(impact.kind),
             HockeyLog::whereName(impact.where),
             static_cast<unsigned>(impact.peakG),
             static_cast<unsigned>(impact.peakG * 100.0f) % 100u);
    if (mSettings.impactLogEn) {
        mLog.appendImpact(impact, static_cast<uint32_t>(mSessionStartUtc),
                          sessionSecAt(impact.timestampMs));
    }
}

void Service::savePeriod(SDK::Fit::LapTrigger trigger)
{
    const HockeyDetector::Stats& st = mDetector.getStats();

    PeriodSummary period{};
    period.duration   = mTimeCounter.getLapValueActive();
    period.shifts     = static_cast<uint16_t>(st.shiftCount - mPeriodStartShifts);
    period.iceTimeSec = st.iceTimeSec - mPeriodStartIceSec;
    mSummary.periods.push_back(period);
    mPeriodStartShifts = st.shiftCount;
    mPeriodStartIceSec = st.iceTimeSec;

    const float lapTime     = static_cast<float>(mTimeCounter.getLapValueActive());
    const float lapDistance = mDistanceCounter.getLapValueActive();

    // A period ended in a pause ends at the pause: the span between the
    // pause and now is not game time.
    const std::time_t endUtc  = mTimeCounter.getEndValue();
    const std::time_t tailSec = mTimeCounter.getCurrent() - endUtc;

    ActivityWriter::LapData fitLap{};
    fitLap.timestamp = endUtc;
    fitLap.timeStart = mTimeCounter.getCurrent() - mTimeCounter.getLapValueTotal();
    fitLap.duration  = lapTime;
    fitLap.elapsed   = std::max(static_cast<float>(mTimeCounter.getLapValueTotal() - tailSec), 0.0f);
    fitLap.distance  = lapDistance;
    fitLap.speedAvg  = speedFromTotals(lapDistance, lapTime);
    fitLap.speedMax  = mSpeedCounter.getLapMaximum();
    fitLap.hrAvg     = mHrCounter.getLapAverage();
    fitLap.hrMax     = mHrCounter.getLapMaximum();
    fitLap.ascent    = mAltitudeCounter.getLapAscent();
    fitLap.descent   = mAltitudeCounter.getLapDescent();
    fitLap.trigger   = trigger;
    mActivityWriter.addLap(fitLap);

    mTrackData.periodNum++;
    LOG_INFO("Period %u saved: %u s, %u shifts\n", mTrackData.periodNum,
             static_cast<unsigned>(period.duration), period.shifts);

    mTimeCounter.resetLap();
    mDistanceCounter.resetLap();
    mSpeedCounter.resetLap();
    mHrCounter.resetLap();
    mAltitudeCounter.resetLap();

    mTrackData.periodTime   = 0;
    mTrackData.periodShifts = 0;
    mLapNotEmpty = false;
}

void Service::buildPartialSummary()
{
    const HockeyDetector::Stats& st = mDetector.getStats();

    // Same end instant as the FIT session.
    mSummary.utc             = mTimeCounter.getEndValue();
    mSummary.time            = mTimeCounter.getValueActive();
    // GPS speed and distance only when GPS covered at least half the game:
    // indoors the few readings that get through are noise.
    const bool gpsGood = mActiveSec > 0 && mGpsSec * 2u >= mActiveSec;
    mSummary.distance        = gpsGood ? mDistanceCounter.getValueActive() : 0.0f;
    mSummary.speedMax        = gpsGood ? mSpeedCounter.getMaximum() : 0.0f;
    mSummary.hrMax           = mHrCounter.getMaximum();
    mSummary.hrAvg           = mHrCounter.getAverage();
    mSummary.calories        = mTrackData.calories;
    mSummary.shifts          = st.shiftCount;
    mSummary.iceTimeSec      = st.iceTimeSec;
    mSummary.longestShiftSec = st.longestShiftSec;
    mSummary.avgShiftSec     = mDetector.averageShiftSec();
    mSummary.falls           = st.falls;
    mSummary.hits            = st.hits;
    mSummary.shots           = st.shots;
    mSummary.avgRecoveryBpm  = st.avgRecoveryBpm;
    mSummary.maxShiftPeakHr  = st.maxShiftPeakHr;
}

void Service::stopTrack(bool discard)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    // Close a shift in progress (a no-op if the pause already did).
    mDetector.finish(mLastSampleMs);

    if (!discard && mSessionNotEmpty) {

        if (mTrackState != Track::State::PAUSED) {
            mActivityWriter.pause(mTimeCounter.getCurrent());
        }

        if (mLapNotEmpty) {
            savePeriod(SDK::Fit::LapTrigger::SessionEnd);
        }

        buildPartialSummary();

        if (!mActivitySummarySerializer.save(mSummary)) {
            LOG_ERROR("Can't save activity summary\n");
        }
        SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);

        const std::tm local = mTimeTracker.getLocalTime(mSummary.utc);
        if (!mLog.appendGame(mSummary, local)) {
            LOG_ERROR("Can't append to games.csv\n");
        }

        ActivityWriter::TrackData fitTrack{};

        // The activity ended when the user paused.
        const std::time_t endUtc  = mTimeCounter.getEndValue();
        const std::time_t tailSec = mTimeCounter.getTrailingPause();

        fitTrack.timestamp = endUtc;
        fitTrack.timeStart = mTimeCounter.getCurrent() - mTimeCounter.getValueTotal();
        fitTrack.duration  = mTimeCounter.getValueActive();
        fitTrack.elapsed   = mTimeCounter.getValueTotal() - tailSec;
        fitTrack.distance  = mDistanceCounter.getValueActive();
        fitTrack.speedAvg  = speedFromTotals(fitTrack.distance, fitTrack.duration);
        fitTrack.speedMax  = mSpeedCounter.getMaximum();
        fitTrack.hrAvg     = mHrCounter.getAverage();
        fitTrack.hrMax     = mHrCounter.getMaximum();
        fitTrack.ascent    = mAltitudeCounter.getAscent();
        fitTrack.descent   = mAltitudeCounter.getDescent();
        fitTrack.calories  = mTrackData.calories;

        if (mActivityWriter.stop(fitTrack)) {
            notifyNewActivity();
        } else {
            LOG_ERROR("activity save failed\n");
            // Not notified: the .fit stays unfinished, and the recovery
            // marker lets the next boot finalize it.
        }
    } else {
        mActivityWriter.discard();
    }

    mTrackState = Track::State::INACTIVE;
    LOG_INFO("Game stopped. Time: %u s, shifts %u, ice %lu s, falls %u, hits %u\n",
             static_cast<uint32_t>(mTimeCounter.getValueActive()),
             mDetector.getStats().shiftCount,
             static_cast<unsigned long>(mDetector.getStats().iceTimeSec),
             mDetector.getStats().falls, mDetector.getStats().hits);

    SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);

    disconnect();
}

void Service::pauseTrack(bool pause)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    if (pause && mTrackState == Track::State::ACTIVE) {
        mTimeCounter.pause();
        mDistanceCounter.pause();
        mSpeedCounter.pause();
        mHrCounter.pause();
        mAltitudeCounter.pause();

        mActivityWriter.pause(mTimeCounter.getCurrent());

        // A shift in progress ends at the pause.
        mDetector.pause(mLastSampleMs);
        updateHockeyData();

        mTrackState = Track::State::PAUSED;
        LOG_INFO("Game paused\n");
        SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);

        buildPartialSummary();
        SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
    } else if (!pause && mTrackState == Track::State::PAUSED) {
        mTimeCounter.resume();
        mDistanceCounter.resume();
        mSpeedCounter.resume();
        mHrCounter.resume();
        mAltitudeCounter.resume();

        mActivityWriter.resume(mTimeCounter.getCurrent());

        mTrackState = Track::State::ACTIVE;
        LOG_INFO("Game resumed\n");
        SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);
    }
}
