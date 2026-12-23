/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   GUI-side state of the Hockey app and its link to the service.
 *
 * Derived from the UNA SDK's RunLVGL example model, with the workout,
 * intervals and alert state removed.
 ******************************************************************************
 */

#ifndef MODEL_HPP
#define MODEL_HPP

#include <cstdint>
#include <ctime>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Interfaces/IGuiLifeCycleCallback.hpp"
#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/GUI/Config.hpp"
#include "SDK/GUI/Button.hpp"

#include "Commands.hpp"
#include "Settings.hpp"
#include "ActivitySummary.hpp"
#include "Track.hpp"
#include "AppMenu.hpp"

namespace App::Config
{
constexpr uint32_t kFrameRate = SDK::GUI::Config::kFrameRate;

constexpr uint32_t kMenuAnimationMs    = 400;                                    // wheel slide
constexpr uint32_t kScreenTimeoutSteps = SDK::Utils::secToTicks(30, kFrameRate);  // 30 s

constexpr uint8_t kHrThresholdsCount = CustomMessage::kHrThresholdsCount;
} // namespace App::Config

namespace App::Game
{
constexpr uint16_t kRegulationPeriods = 3;   ///< Then the watch asks about overtime
} // namespace App::Game

namespace App::Display
{
constexpr float kMinDist = 0.0f;   ///< km or mi  -- negative = no data
constexpr float kMinPace = 30.0f;  ///< sec/km or sec/mi
constexpr float kMinHR = 20.0f;    ///< bpm -- below physiological minimum
} // namespace App::Display


class ModelListener;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    Model();

    void bind(ModelListener* listener) { modelListener = listener; }

    App::MenuNav::Nav& menu() { return mMenu; }

    void handleKeyEvent(uint8_t key);
    void resetIdleTimer();
    void exitApp();

    void getDate(uint8_t& month, uint8_t& day, uint8_t& weekday) const;
    void getTime(uint8_t& h, uint8_t& m, uint8_t& s) const;

    uint8_t getBatteryLevel() const;

    bool isUnitsImperial() const;
    bool is12HourFormat() const;
    const uint8_t* getHrThresholds() const;
    uint8_t        getHrThresholdsCount() const;
    const Settings& getSettings() const;
    void saveSettings(const Settings& sett);

    bool hasGpsFix() const;

    uint8_t getAccessoryState() const;

    enum class HoldConfirmMode { Finish, Discard, EndPeriod };
    void setHoldConfirmMode(HoldConfirmMode mode);
    HoldConfirmMode getHoldConfirmMode() const;
    /// Ending a period by holding R1 (after its first 0.5 s) or R2.
    void setHoldWithR1(bool r1) { mHoldWithR1 = r1; }
    bool holdWithR1() const { return mHoldWithR1; }

    void setLapFromPauseMenu(bool fromPauseMenu);
    bool isLapFromPauseMenu() const;

    void trackStart();
    bool isTrackActive() const;
    void trackPause();
    void trackResume();
    /// Between End Period and the start of the next one: the game is paused
    /// and the pause menu offers to start the next period.
    bool isIntermission() const { return mIntermission; }
    /// Periods ended so far (regulation and overtime).
    uint16_t periodsEnded() const { return mTrackData.periodNum; }
    bool isTrackPaused() const;
    const Track::Data& getTrackData() const;
    /// End the period (the lap button).
    void saveLap();
    /// End the period from the live screen (hold R2, or the break prompt):
    /// pause for the intermission and end it. The caller opens the pause
    /// menu, which shows the period pop-up when the service confirms.
    void endPeriodNow();
    void saveTrack();
    void discardTrack();
    /// The summary on show: a past game while browsing History, else the last game.
    bool isTrackSummaryAvailable() const;
    const ActivitySummary& getTrackSummary() const;

    // History: saved games from games.csv, newest first.
    void requestHistory();
    bool historyReady() const { return mHistoryReady; }
    uint8_t historyCount() const { return mHistoryCount; }
    const CustomMessage::HistoryEntry& historyEntry(uint8_t i) const { return mHistory[i]; }
    /// Open a game (the summary arrives through onActivitySummary).
    void openHistory(uint8_t index);
    void closeHistory() { mHistoryView = false; }
    bool isHistoryView() const { return mHistoryView; }
    uint8_t historyIndex() const { return mHistoryIndex; }

    enum class Popup : uint8_t { None, Lap, Break };
    Popup waitingPopup() const { return mWaitingCount > 0 ? mWaiting[0] : Popup::None; }
    void takePopup(Popup popup);

    /// The period just ended, for the pop-up.
    struct LapInfo {
        uint32_t    num    = 0;   ///< Periods ended, including this one
        std::time_t time   = 0;   ///< Active seconds in the period
        uint16_t    shifts = 0;   ///< Shifts in the period
    };
    const LapInfo& getLap() const { return mLap; }

private:
    ModelListener*           modelListener;
    const SDK::Kernel&       mKernel;

    void onStart()   override;
    void onFrame()   override;
    void onResume()  override;
    void onSuspend() override;
    void onStop()    override;

    bool customMessageHandler(SDK::MessageBase* message) override;

    void decIdleTimer();
    void waitPopup(Popup popup);
    static bool isClick(uint8_t key);

    bool     mIsRunning  = false;
    uint32_t mIdleTimer  = 0;

    App::MenuNav::Nav mMenu {};
    std::tm           mTime {};

    bool mUnitsImperial = false;
    bool mTimeFormat12h = false;
    uint8_t mHrThresholds[App::Config::kHrThresholdsCount] = {};
    uint8_t mHrThresholdsCount = App::Config::kHrThresholdsCount;
    Settings mSettings {};

    bool    mGpsFix         = false;
    uint8_t mBatteryLevel   = 0;
    uint8_t mAccessoryState = 0;   // SDK::Accessory::State (0 = UNAVAILABLE)

    // Track
    HoldConfirmMode        mHoldConfirmMode  = HoldConfirmMode::Discard;
    bool                   mHoldWithR1       = false;
    bool                   mLapFromPauseMenu = false;
    Track::State           mTrackState       {};
    const ActivitySummary* mActivitySummary  = nullptr;
    const ActivitySummary* mHistorySummary   = nullptr;

    CustomMessage::HistoryEntry mHistory[CustomMessage::kHistoryMax] {};
    uint8_t mHistoryCount = 0;
    uint8_t mHistoryTotal = 0;
    bool    mHistoryReady = false;
    bool    mHistoryView  = false;
    uint8_t mHistoryIndex = 0;
    Track::Data            mTrackData        {};

    static constexpr uint8_t kPopups = 2;  ///< Popup kinds besides None
    Popup   mWaiting[kPopups] {};
    uint8_t mWaitingCount = 0;
    LapInfo mLap {};
    bool    mIntermission = false;
};

#endif // MODEL_HPP
