/**
 ******************************************************************************
 * @file    TrackScreen.cpp
 * @brief   The live activity screen (see TrackScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Assets.hpp"
#include "gui/Format.hpp"
#include "gui/Strings.hpp"

#include <cstring>

#include "SDK/Utils/ClockTime.hpp"

using namespace SDK::GUI;
using F = Theme::Font;

namespace
{
// Status face clock geometry (TrackFaceStatus.hpp).
constexpr int32_t kTimeY       = 63;
constexpr int32_t kMeridiemY   = 105;
constexpr int32_t kMeridiemGap = 5;

void setHidden(lv_obj_t* obj, bool hidden)
{
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

void setColor(lv_obj_t* obj, uint32_t color)
{
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
}

constexpr uint16_t kFacesGps[]   = { App::MenuNav::TrackView::ID_SHIFT, App::MenuNav::TrackView::ID_GAME,
                                     App::MenuNav::TrackView::ID_EVENTS, App::MenuNav::TrackView::ID_SKATE,
                                     App::MenuNav::TrackView::ID_STATUS };
constexpr uint16_t kFacesNoGps[] = { App::MenuNav::TrackView::ID_SHIFT, App::MenuNav::TrackView::ID_GAME,
                                     App::MenuNav::TrackView::ID_EVENTS, App::MenuNav::TrackView::ID_STATUS };
} // namespace

TrackScreen::TrackScreen(Model& model)
    : Screen(model)
{
}

void TrackScreen::build()
{
    mIndicator = std::make_unique<Widgets::ScrollIndicator>(mRoot, Widgets::ScrollIndicator::kSmall);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::NONE, Widgets::Buttons::NONE);

    buildFaceStatus();
    buildFaceSkate();
    buildFaceEvents();
    buildFaceGame();
    buildFaceShift();
}

/// Layout shared by the faces (the Run app's): a top value under a caption,
/// a two-column middle row, a bottom value above its caption.
void TrackScreen::buildFaceShift()
{
    lv_obj_t* f = mFaceShift = Theme::container(mRoot, 0, 0, 240, 240);
    mStateCaption = Theme::label(f, F::Italic18, "Bench", 0, 10, 240);
    mStateValue   = Theme::label(f, F::SemiBold40, "0:00", 0, 30, 240);
    Theme::hline(f, 35, 79, 170);
    Theme::label(f, F::Italic18, "Shifts", 20, 88, 88);
    mShiftsValue = Theme::label(f, F::SemiBold35, "0", 9, 111, 118);
    Theme::vline(f, 119, 79, 80);
    Theme::label(f, F::Italic18, "HR", 132, 88, 88);
    mShiftHrValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 114, 111, 118);
    Theme::hline(f, 35, 159, 170);
    mGameTimer     = Theme::label(f, F::SemiBold35, "0:00:00", 35, 162, 170);
    mPeriodCaption = Theme::label(f, F::Italic18, "Period 1", 0, 204, 240);
}

void TrackScreen::buildFaceGame()
{
    lv_obj_t* f = mFaceGame = Theme::container(mRoot, 0, 0, 240, 240);
    mHrZone  = std::make_unique<Widgets::HeartRateZone>(f, 15, 4);
    mHrValue = Theme::label(f, F::SemiBold40, Strings::kNoValue, 75, 29, 90);
    Theme::label(f, F::Regular18, "HR", 160, 50, 45, LV_TEXT_ALIGN_LEFT);
    Theme::hline(f, 35, 79, 170);
    Theme::label(f, F::Italic18, "Last Shift", 14, 88, 100);
    mLastShift = Theme::label(f, F::SemiBold35, Strings::kNoValue, 9, 111, 118);
    Theme::vline(f, 119, 79, 80);
    Theme::label(f, F::Italic18, "Recovery", 126, 88, 100);
    mRecovery = Theme::label(f, F::SemiBold35, Strings::kNoValue, 114, 111, 118);
    Theme::hline(f, 35, 159, 170);
    mIceTime = Theme::label(f, F::SemiBold35, "0:00", 35, 162, 170);
    Theme::label(f, F::Italic18, "Ice Time", 0, 204, 240);
}

void TrackScreen::buildFaceEvents()
{
    lv_obj_t* f = mFaceEvents = Theme::container(mRoot, 0, 0, 240, 240);
    Theme::label(f, F::Italic18, "Avg Shift", 0, 10, 240);
    mAvgShift = Theme::label(f, F::SemiBold40, Strings::kNoValue, 0, 30, 240);
    Theme::hline(f, 35, 79, 170);
    Theme::label(f, F::Italic18, "Falls", 20, 88, 88);
    mFalls = Theme::label(f, F::SemiBold35, "0", 9, 111, 118);
    Theme::vline(f, 119, 79, 80);
    Theme::label(f, F::Italic18, "Hits", 132, 88, 88);
    mHits = Theme::label(f, F::SemiBold35, "0", 114, 111, 118);
    Theme::hline(f, 35, 159, 170);
    mShots = Theme::label(f, F::SemiBold35, "0", 35, 162, 170);
    Theme::label(f, F::Italic18, "Shots", 0, 204, 240);
}

void TrackScreen::buildFaceSkate()
{
    lv_obj_t* f = mFaceSkate = Theme::container(mRoot, 0, 0, 240, 240);
    Theme::label(f, F::Italic18, "Distance", 0, 10, 240);
    mDistValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 53, 30, 134);
    mDistUnits = Theme::label(f, F::Regular18, Strings::kKm, 178, 48, 45, LV_TEXT_ALIGN_LEFT);
    Theme::hline(f, 35, 79, 170);
    Theme::label(f, F::Italic18, "Speed", 20, 88, 88);
    mSpeedValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 9, 111, 118);
    Theme::vline(f, 119, 79, 67);
    Theme::label(f, F::Italic18, "Max", 132, 88, 88);
    mMaxSpeed = Theme::label(f, F::SemiBold35, Strings::kNoValue, 114, 111, 118);
    mSpeedUnits = Theme::label(f, F::Regular16, "km/h", 0, 148, 240);
    Theme::hline(f, 35, 166, 170);
    mSkateTimer = Theme::label(f, F::SemiBold35, "0:00:00", 35, 168, 170);
}

void TrackScreen::buildFaceStatus()
{
    lv_obj_t* f = mFaceStatus = Theme::container(mRoot, 0, 0, 240, 240);
    mSensorRow = std::make_unique<Widgets::SensorStatusRow>(f, 0, 20, 240, 24);
    Theme::hline(f, 35, 62, 170);
    // Digits and AM/PM are sized to their text and centred as a group in setTime().
    mDayTime = Theme::label(f, F::SemiBold60, "--:--", 0, kTimeY, LV_SIZE_CONTENT, LV_TEXT_ALIGN_LEFT);
    mMeridiem = Theme::label(f, F::Medium18, "AM", 0, kMeridiemY, LV_SIZE_CONTENT, LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(mMeridiem, LV_OBJ_FLAG_HIDDEN);
    Theme::hline(f, 35, 136, 170);
    mBattery = std::make_unique<Widgets::Battery>(f, 76, 153);
    mPercent = Theme::label(f, F::Medium25, "0%", 42, 187, 157);
}

const uint16_t* TrackScreen::faces(uint16_t& count) const
{
    if (mHasGps) {
        count = sizeof(kFacesGps) / sizeof(kFacesGps[0]);
        return kFacesGps;
    }
    count = sizeof(kFacesNoGps) / sizeof(kFacesNoGps[0]);
    return kFacesNoGps;
}

uint16_t TrackScreen::faceIndex(uint16_t id) const
{
    uint16_t count = 0;
    const uint16_t* list = faces(count);
    for (uint16_t i = 0; i < count; ++i) {
        if (list[i] == id) {
            return i;
        }
    }
    return count;
}

void TrackScreen::onShow()
{
    mLeaving = false;
    mModel.menu().track.action.reset();

    const Track::Data& data = mModel.getTrackData();
    mHasGps = mModel.hasGpsFix() || data.distance > 0.0f;

    mIsImperial       = mModel.isUnitsImperial();
    mIs12Hour         = mModel.is12HourFormat();
    mHrThresholdCount = mModel.getHrThresholdsCount() < App::Config::kHrThresholdsCount
                            ? mModel.getHrThresholdsCount()
                            : static_cast<uint8_t>(App::Config::kHrThresholdsCount);
    memcpy(mHrThresholds, mModel.getHrThresholds(), mHrThresholdCount);

    uint16_t count = 0;
    faces(count);
    mIndicator->setCount(count);
    showFace(mModel.menu().track.get());

    onTrackData(data);
    uint8_t h = 0, m = 0, s = 0;
    mModel.getTime(h, m, s);
    setTime(h, m);
    onBatteryLevel(mModel.getBatteryLevel());
    onGpsFix(mModel.hasGpsFix());
    onAccessoryStatus(mModel.getAccessoryState(), "");

    if (mModel.waitingPopup() != Model::Popup::None) {
        showPopup();
    }
}

void TrackScreen::stopR1Hold()
{
    if (mR1Hold) {
        lv_timer_delete(mR1Hold);
        mR1Hold = nullptr;
    }
}

void TrackScreen::r1HoldCb(lv_timer_t* t)
{
    auto* self = static_cast<TrackScreen*>(lv_timer_get_user_data(t));
    self->mR1Hold = nullptr;   // one-shot: LVGL deletes it after this call
    // Still held after 0.5 s: hold to end the period (the ring takes the rest).
    self->mModel.setHoldConfirmMode(Model::HoldConfirmMode::EndPeriod);
    self->mModel.setHoldWithR1(true);
    ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
}

void TrackScreen::onHide()
{
    stopR1Hold();
    mModel.menu().track.set(mFaceId);
}

void TrackScreen::showFace(uint16_t id)
{
    uint16_t count = 0;
    const uint16_t* list = faces(count);
    uint16_t index = faceIndex(id);
    if (index >= count) {
        index = 0;
    }
    id      = list[index];
    mFaceId = id;
    setHidden(mFaceShift,  id != FaceId::ID_SHIFT);
    setHidden(mFaceGame,   id != FaceId::ID_GAME);
    setHidden(mFaceEvents, id != FaceId::ID_EVENTS);
    setHidden(mFaceSkate,  id != FaceId::ID_SKATE);
    setHidden(mFaceStatus, id != FaceId::ID_STATUS);
    mIndicator->setActive(index);
}

void TrackScreen::showPopup()
{
    mLeaving = ScreenManager::instance().goToWaitingPopup();
}

void TrackScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    uint16_t count = 0;
    const uint16_t* list = faces(count);
    const uint16_t index = faceIndex(mFaceId);
    switch (code) {
        case Btn::L1:
            showFace(list[index == 0 || index >= count ? count - 1 : index - 1]);
            break;
        case Btn::L2:
            showFace(list[index + 1 >= count ? 0 : index + 1]);
            break;
        case Btn::R1_PRESS:
            // Wait to see whether this is a click (pause menu) or a hold.
            stopR1Hold();
            mR1Hold = lv_timer_create(&TrackScreen::r1HoldCb, kR1HoldStartMs, this);
            lv_timer_set_repeat_count(mR1Hold, 1);
            break;
        case Btn::R1_RELEASE:
            stopR1Hold();
            break;
        case Btn::R1:
            stopR1Hold();
            ScreenManager::instance().goTo(ScreenId::TrackAction);
            break;
        case Btn::R2_PRESS:
            // Hold to end the period; the ring screen cancels on release.
            mModel.setHoldConfirmMode(Model::HoldConfirmMode::EndPeriod);
            mModel.setHoldWithR1(false);
            ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
            break;
        default:
            break;   // A short R2 press: nothing, on purpose
    }
}

void TrackScreen::onTrackData(const Track::Data& data)
{
    if (mLeaving) {
        return;
    }
    if (mModel.waitingPopup() != Model::Popup::None) {
        showPopup();
        if (mLeaving) {
            return;
        }
    }

    // The Skate face joins once GPS has given something.
    if (!mHasGps && data.distance > 0.0f) {
        mHasGps = true;
        uint16_t count = 0;
        faces(count);
        mIndicator->setCount(count);
        showFace(mFaceId);
    }

    char buf[24];
    const bool hasHr = data.hr >= App::Display::kMinHR;

    // Shift face
    if (data.onIce != mOnIce) {
        mOnIce = data.onIce;
        lv_label_set_text(mStateCaption, mOnIce ? "On Ice" : "Bench");
        setColor(mStateValue, mOnIce ? Color::CYAN : Color::WHITE);
    }
    Fmt::mmss(buf, sizeof(buf), data.stateSec);
    lv_label_set_text(mStateValue, buf);
    Fmt::count(buf, sizeof(buf), data.shiftCount);
    lv_label_set_text(mShiftsValue, buf);
    Fmt::heartRate(buf, sizeof(buf), hasHr ? data.hr : 0.0f);
    lv_label_set_text(mShiftHrValue, buf);
    Fmt::hms(buf, sizeof(buf), data.totalTime);
    lv_label_set_text(mGameTimer, buf);
    Fmt::periodName(buf, sizeof(buf), data.periodNum + 1u);   // periods ended + the current one
    lv_label_set_text(mPeriodCaption, buf);

    // Game face
    Fmt::heartRate(buf, sizeof(buf), hasHr ? data.hr : 0.0f);
    lv_label_set_text(mHrValue, buf);
    mHrZone->setHR(hasHr ? data.hr : 0.0f, mHrThresholds, mHrThresholdCount);
    if (data.lastShiftSec > 0) {
        Fmt::mmss(buf, sizeof(buf), data.lastShiftSec);
    } else {
        snprintf(buf, sizeof(buf), "%s", Strings::kNoValue);
    }
    lv_label_set_text(mLastShift, buf);
    if (data.lastRecoveryBpm > 0) {
        snprintf(buf, sizeof(buf), "-%u", static_cast<unsigned>(data.lastRecoveryBpm));
    } else {
        snprintf(buf, sizeof(buf), "%s", Strings::kNoValue);
    }
    lv_label_set_text(mRecovery, buf);
    Fmt::mmss(buf, sizeof(buf), data.iceTimeSec);
    lv_label_set_text(mIceTime, buf);

    // Events face
    if (data.avgShiftSec > 0) {
        Fmt::mmss(buf, sizeof(buf), data.avgShiftSec);
    } else {
        snprintf(buf, sizeof(buf), "%s", Strings::kNoValue);
    }
    lv_label_set_text(mAvgShift, buf);
    Fmt::count(buf, sizeof(buf), data.falls);
    lv_label_set_text(mFalls, buf);
    Fmt::count(buf, sizeof(buf), data.hits);
    lv_label_set_text(mHits, buf);
    Fmt::count(buf, sizeof(buf), data.shots);
    lv_label_set_text(mShots, buf);

    // Skate face
    Fmt::distanceTotal(buf, sizeof(buf), Fmt::distUnits(data.distance, mIsImperial));
    lv_label_set_text(mDistValue, buf);
    lv_label_set_text(mDistUnits, Fmt::units(mIsImperial));
    Fmt::speed(buf, sizeof(buf), data.speed, mIsImperial);
    lv_label_set_text(mSpeedValue, buf);
    Fmt::speed(buf, sizeof(buf), data.maxSpeed, mIsImperial);
    lv_label_set_text(mMaxSpeed, buf);
    lv_label_set_text(mSpeedUnits, mIsImperial ? "mph" : "km/h");
    Fmt::hms(buf, sizeof(buf), data.totalTime);
    lv_label_set_text(mSkateTimer, buf);

    mHrSource = data.hrSource;
    updateHrIcon();
}

void TrackScreen::onBatteryLevel(uint8_t level)
{
    mBattery->setLevel(level);
    lv_label_set_text_fmt(mPercent, "%u%%", level);
}

void TrackScreen::onTime(uint8_t hour, uint8_t minute, uint8_t /*sec*/)
{
    setTime(hour, minute);
}

void TrackScreen::setTime(uint8_t h, uint8_t m)
{
    const SDK::Clock::Hour12 civil = SDK::Clock::to12Hour(h);
    lv_label_set_text_fmt(mDayTime, "%u:%02u", mIs12Hour ? civil.hour : h, m);

    // Centre digits (+ suffix) as one group on the 240 px face, as the Run app does.
    lv_obj_update_layout(mDayTime);
    const int32_t timeW = lv_obj_get_width(mDayTime);
    int32_t groupW = timeW;
    int32_t merW   = 0;
    if (mIs12Hour) {
        lv_label_set_text(mMeridiem, civil.pm ? "PM" : "AM");
        lv_obj_remove_flag(mMeridiem, LV_OBJ_FLAG_HIDDEN);
        lv_obj_update_layout(mMeridiem);
        merW   = lv_obj_get_width(mMeridiem);
        groupW = timeW + kMeridiemGap + merW;
    } else {
        lv_obj_add_flag(mMeridiem, LV_OBJ_FLAG_HIDDEN);
    }
    const int32_t left = (240 - groupW) / 2;
    lv_obj_set_pos(mDayTime, left, kTimeY);
    if (mIs12Hour) {
        lv_obj_set_pos(mMeridiem, left + timeW + kMeridiemGap, kMeridiemY);
    }
}

void TrackScreen::onLapChanged(uint8_t /*lapEnd*/)
{
    showPopup();
}

void TrackScreen::onBreakReminder()
{
    showPopup();
}

void TrackScreen::onGpsFix(bool acquired)
{
    mSensorRow->setGps(Widgets::SensorStatusRow::gpsState(acquired));
    if (acquired && !mHasGps) {
        mHasGps = true;
        uint16_t count = 0;
        faces(count);
        mIndicator->setCount(count);
        showFace(mFaceId);
    }
}

void TrackScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mAccessoryState = state;
    updateHrIcon();
}

void TrackScreen::updateHrIcon()
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrStateFromSource(mAccessoryState, mHrSource));
}
