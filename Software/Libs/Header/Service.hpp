#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <ctime>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/Metrics/MonotonicTime.hpp"
#include "SDK/Metrics/MonotonicCounter.hpp"
#include "SDK/Metrics/VariableCounter.hpp"
#include "SDK/Metrics/DeltaCounter.hpp"
#include "SDK/Metrics/ThrottledSample.hpp"
#include "SDK/Filters/SimpleLPF.hpp"
#include "SDK/Messages/CommandMessages.hpp"

#include "SettingsSerializer.hpp"
#include "ActivitySummarySerializer.hpp"
#include "ActivityWriter.hpp"
#include "Commands.hpp"
#include "HockeyDetector.hpp"
#include "HockeyLog.hpp"
#include "Calories.hpp"

/**
 * The Hockey service: the Run app's service with the running features
 * (intervals, workouts, pace alerts, stride calibration) taken out and the
 * hockey detector put in. A lap is a period.
 */
class Service : public HockeyDetector::IListener
{
public:
    Service(SDK::Kernel &kernel);

    virtual ~Service();

    void run();

private:
    // -- Constants ------------------------------------------------------------

    static constexpr uint32_t skBacklightTimeout     = 5000;
    static constexpr uint32_t skSamplePeriod         = 1000;
    static constexpr uint32_t skSampleLatency        = 1000;
    static constexpr uint32_t skBatteryLogPeriodMs   = 5 * 60 * 1000;
    static constexpr float    skFusionSampleRateHz   = 100.0f;
    static constexpr std::size_t skPeriodReserve     = 4;

    // -- Infrastructure -------------------------------------------------------

    SDK::Kernel&          mKernel;
    bool                  mGuiStarted;

    // -- Settings & persistence -----------------------------------------------

    Settings                  mSettings;
    bool                      mIsImperial = false;
    bool                      mTimeFormat12h = false;
    float                     mWeightKg = Calories::kDefaultWeightKg;  ///< Watch profile
    uint8_t                   mHrThresholds[CustomMessage::kHrThresholdsCount] = {};
    SettingsSerializer        mSettingsSerializer;
    ActivitySummary           mSummary;
    ActivitySummarySerializer mActivitySummarySerializer;
    ActivitySummary           mHistorySummary {};   ///< A past game opened from History
    ActivityWriter            mActivityWriter;
    HockeyLog                 mLog;

    // -- Sensors --------------------------------------------------------------

    SDK::Sensor::Connection mSensorGpsLocation;
    SDK::Sensor::Connection mSensorGpsSpeed;
    SDK::Sensor::Connection mSensorGpsDistance;
    SDK::Sensor::Connection mSensorPressure;
    SDK::Sensor::Connection mSensorHr;
    SDK::Sensor::Connection mSensorBatteryLevel;
    SDK::Sensor::Connection mSensorBatteryMetrics;
    SDK::Sensor::Connection mSensorWristMotion;
    SDK::Sensor::Connection mSensorFusion;
    bool                    mIsSensorsConnected = false;

    float mGpsSpeedMs    = 0.0f;
    bool  mGpsSpeedValid = false;

    // -- Metrics --------------------------------------------------------------

    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTimeTracker;
    SDK::Metric::MonotonicCounter<std::time_t>          mTimeCounter;
    SDK::Metric::MonotonicCounter<float>                mDistanceCounter;
    SDK::Metric::VariableCounter                        mSpeedCounter;
    SDK::Metric::VariableCounter                        mHrCounter;
    uint8_t                                             mHrSource = 0;
    uint8_t                                             mHrOpticalBpm = 0;
    uint8_t                                             mHrExternalBpm = 0;
    SDK::Filter::SimpleLPF                              mAltitudeFilter;
    SDK::Metric::DeltaCounter                           mAltitudeCounter;

    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatterySoc;
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatteryVoltage;

    // -- GPS state ------------------------------------------------------------

    struct {
        bool     fix;
        float    latitude;
        float    longitude;
        float    altitude;
        uint32_t timestamp;

        void reset()
        {
            fix       = false;
            latitude  = 0.0f;
            longitude = 0.0f;
            altitude  = 0.0f;
            timestamp = 0;
        }
    } mGps{};

    float mSeaLevelPressure = 0.0f; // Pa

    // -- Track state ----------------------------------------------------------

    Track::State mTrackState          = Track::State::INACTIVE;
    bool         mPreviousGpsFixState = false;
    bool         mGpsInitialConnectFailed = false;
    bool         mGpsWanted           = false;
    bool         mSessionNotEmpty     = false;
    bool         mLapNotEmpty         = false;
    Track::Data  mTrackData{};

    // -- Hockey ---------------------------------------------------------------

    HockeyDetector mDetector;
    std::time_t    mSessionStartUtc     = 0;
    uint16_t       mPeriodStartShifts   = 0;  ///< Shift count when the period started
    uint32_t       mPeriodStartIceSec   = 0;  ///< Completed ice time when the period started
    bool           mShiftAlertPlayed    = false;
    bool           mBreakReminded       = false;  ///< Asked once per bench stretch
    uint32_t       mActiveSec           = 0;      ///< Game seconds
    uint32_t       mGpsSec              = 0;      ///< ... of them with a GPS speed
    uint32_t       mLastSampleMs        = 0;  ///< Latest fusion timestamp

    /// HockeyDetector::IListener
    void onShiftStart(uint32_t startMs) override;
    void onShiftEnd(const HockeyDetector::ShiftInfo& shift) override;
    void onImpact(const HockeyDetector::ImpactInfo& impact) override;
    /// Game seconds at a detector timestamp (events are reported late).
    uint32_t sessionSecAt(uint32_t detectorMs) const;

    void updateHockeyData();
    void processShiftAlert();
    void processBreakAlert();

    // -- Lifecycle ------------------------------------------------------------

    void connectGps();
    void connectSensors(); // All except GPS
    void disconnect();
    void onStartGUI();
    void onStopGUI();

    // -- Sensor data dispatch -------------------------------------------------

    void handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data);

    // -- Event handlers -------------------------------------------------------

    void handleEvent(const CustomMessage::TrackStart& event);
    void handleEvent(const CustomMessage::TrackStop& event);
    void handleEvent(const CustomMessage::SettingsSave& event);
    void handleEvent(const CustomMessage::TrackPause& event);
    void handleEvent(const CustomMessage::TrackResume& event);
    void handleEvent(const CustomMessage::ManualLap& event);
    void handleEvent(const CustomMessage::HistoryRequest& event);
    void handleEvent(const CustomMessage::HistoryOpen& event);

    // -- Track control --------------------------------------------------------

    void sendInitialInfoToGui();
    void startTrack(std::time_t utc);
    void processTrack();
    void savePeriod(SDK::Fit::LapTrigger trigger);
    void stopTrack(bool discard);
    void pauseTrack(bool pause);
    void buildPartialSummary();
    ActivityWriter::RecordData prepareRecordData();
    bool hasTrustedHr() const;

    // -- Notifications --------------------------------------------------------

    void setCapabilities();
    void requestAccessoryPrepare();
    void requestAccessoryRelease();
    void notifyFirstFix();
    void notifyLapEnd();
    void notifyNewActivity();
    void backlightOn(uint32_t timeoutMs = skBacklightTimeout);
    void playBuzzerPattern(uint16_t beepMs, uint8_t count = 1, uint16_t silenceMs = 100, uint8_t volume = 100);
    void playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count = 1, uint16_t silenceMs = 100);
};

#endif // SERVICE_HPP
