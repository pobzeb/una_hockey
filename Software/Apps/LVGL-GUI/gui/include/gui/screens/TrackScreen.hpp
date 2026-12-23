/**
 ******************************************************************************
 * @file    TrackScreen.hpp
 * @brief   The live game screen. Faces: Shift (on ice / bench timer), Game
 *          (heart rate, last shift, recovery), Events (avg shift, falls, hits,
 *          shots), Skate (GPS distance and speed, once there is a fix) and
 *          Status. L1/L2 page faces, R1 pauses and opens the action menu;
 *          holding R1 or R2 ends the period (a short press does nothing, so a
 *          glove cannot end one by accident).
 *
 * Derived from the UNA SDK's RunLVGL example TrackScreen.
 ******************************************************************************
 */

#ifndef TRACK_SCREEN_HPP
#define TRACK_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class TrackScreen : public Screen
{
public:
    explicit TrackScreen(Model& model);

    // Screen
    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;

    // ModelListener
    void onTrackData(const Track::Data& data) override;
    void onBatteryLevel(uint8_t level) override;
    void onTime(uint8_t hour, uint8_t minute, uint8_t sec) override;
    void onLapChanged(uint8_t lapEnd) override;
    void onBreakReminder() override;
    void onGpsFix(bool acquired) override;
    void onAccessoryStatus(uint8_t state, const char* name) override;

protected:
    void build() override;

private:
    using FaceId = App::MenuNav::TrackView::Id;

    void buildFaceShift();
    void buildFaceGame();
    void buildFaceEvents();
    void buildFaceSkate();
    void buildFaceStatus();
    /// The faces shown, in L2 order: Skate only once GPS has been seen.
    const uint16_t* faces(uint16_t& count) const;
    uint16_t faceIndex(uint16_t id) const;  ///< Its place in faces(), or count
    void showFace(uint16_t id);
    void showPopup();
    void setTime(uint8_t h, uint8_t m);
    void updateHrIcon();
    void stopR1Hold();
    static void r1HoldCb(lv_timer_t* t);

    /// Runs while R1 is down: a click (under 0.5 s) opens the pause menu,
    /// a longer press turns into "hold to end the period".
    lv_timer_t* mR1Hold = nullptr;
    static constexpr uint32_t kR1HoldStartMs = 500;

    lv_obj_t* mFaceShift  = nullptr;
    lv_obj_t* mFaceGame   = nullptr;
    lv_obj_t* mFaceEvents = nullptr;
    lv_obj_t* mFaceSkate  = nullptr;
    lv_obj_t* mFaceStatus = nullptr;

    // Shift face
    lv_obj_t* mStateCaption = nullptr;
    lv_obj_t* mStateValue   = nullptr;
    lv_obj_t* mShiftsValue  = nullptr;
    lv_obj_t* mShiftHrValue = nullptr;
    lv_obj_t* mGameTimer    = nullptr;
    lv_obj_t* mPeriodCaption = nullptr;

    // Game face
    std::unique_ptr<Widgets::HeartRateZone> mHrZone;
    lv_obj_t* mHrValue       = nullptr;
    lv_obj_t* mLastShift     = nullptr;
    lv_obj_t* mRecovery      = nullptr;
    lv_obj_t* mIceTime       = nullptr;

    // Events face
    lv_obj_t* mAvgShift      = nullptr;
    lv_obj_t* mFalls         = nullptr;
    lv_obj_t* mHits          = nullptr;
    lv_obj_t* mShots         = nullptr;

    // Skate face
    lv_obj_t* mDistValue  = nullptr;
    lv_obj_t* mDistUnits  = nullptr;
    lv_obj_t* mSpeedValue = nullptr;
    lv_obj_t* mMaxSpeed   = nullptr;
    lv_obj_t* mSpeedUnits = nullptr;
    lv_obj_t* mSkateTimer = nullptr;

    // Status face
    lv_obj_t* mDayTime  = nullptr;
    lv_obj_t* mMeridiem = nullptr;
    lv_obj_t* mPercent  = nullptr;
    std::unique_ptr<Widgets::Battery>         mBattery;
    std::unique_ptr<Widgets::SensorStatusRow> mSensorRow;

    std::unique_ptr<Widgets::Buttons>         mButtons;
    std::unique_ptr<Widgets::ScrollIndicator> mIndicator;

    bool     mLeaving       = false;  ///< A pop-up is to replace this screen
    bool     mHasGps        = false;  ///< A fix or some distance: show Skate
    bool     mOnIce         = false;
    uint16_t mFaceId        = FaceId::ID_SHIFT;
    bool     mIsImperial    = false;
    bool     mIs12Hour      = false;
    uint8_t  mHrThresholds[App::Config::kHrThresholdsCount] = {};
    uint8_t  mHrThresholdCount = 0;
    uint8_t  mAccessoryState   = 0;
    uint8_t  mHrSource         = 0;
};

#endif // TRACK_SCREEN_HPP
