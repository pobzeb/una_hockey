/**
 ******************************************************************************
 * @file    TrackHoldConfirmScreen.cpp
 * @brief   Hold-to-confirm for ending an activity (see the header).
 ******************************************************************************
 */

#include "gui/screens/TrackHoldConfirmScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Assets.hpp"

using namespace SDK::GUI;

TrackHoldConfirmScreen::TrackHoldConfirmScreen(Model& model)
    : Screen(model)
{
}

TrackHoldConfirmScreen::~TrackHoldConfirmScreen()
{
    lv_anim_delete(this, nullptr);
}

void TrackHoldConfirmScreen::build()
{
    mMode = mModel.getHoldConfirmMode();
    const bool finish    = mMode == Model::HoldConfirmMode::Finish;
    const bool endPeriod = mMode == Model::HoldConfirmMode::EndPeriod;
    mWithR1 = !endPeriod || mModel.holdWithR1();
    // Holding R1 already took 0.5 s before this screen: 2 s in all.
    mHoldMs = !endPeriod ? kHoldMs : mWithR1 ? kHoldEndPeriodMs - 500u : kHoldEndPeriodMs;

    // Green to finish, red to discard, teal to end a period.
    const uint32_t color = endPeriod ? Color::CYAN : finish ? Color::CHARTREUSE : Color::RED;
    mRing = std::make_unique<Widgets::TimerRing>(mRoot);
    mRing->setColor(color);

    // R1 (R2 to end a period) confirms. No back hint: releasing it cancels.
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    if (endPeriod) {
        mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                      mWithR1 ? Widgets::Buttons::WHITE : Widgets::Buttons::NONE,
                      mWithR1 ? Widgets::Buttons::NONE : Widgets::Buttons::WHITE);
    } else {
        mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                      finish ? Widgets::Buttons::GREEN : Widgets::Buttons::RED,
                      Widgets::Buttons::NONE);
    }

    Theme::imageTinted(mRoot, &img_tickgreen_22x17, 186, 60, color);
    Theme::label(mRoot, Theme::Font::Medium18,
                 endPeriod ? "Hold to\nEnd Period" : finish ? "Hold to\nFinish" : "Hold to\nDiscard",
                 53, 67, 133);
    mNumber = Theme::label(mRoot, Theme::Font::SemiBold60, "3", 102, 103, 36);
}

void TrackHoldConfirmScreen::onShow()
{
    mModel.resetIdleTimer();

    // The hold began on the action menu (R1 press); count down right away.
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, this);
    lv_anim_set_values(&a, 0, static_cast<int32_t>(mHoldMs));
    lv_anim_set_duration(&a, mHoldMs);
    lv_anim_set_exec_cb(&a, &TrackHoldConfirmScreen::animExecCb);
    lv_anim_set_completed_cb(&a, &TrackHoldConfirmScreen::animReadyCb);
    lv_anim_start(&a);
}

void TrackHoldConfirmScreen::onKey(uint8_t code)
{
    // Releasing the button before the countdown completes cancels.
    const uint8_t release = mWithR1 ? SDK::GUI::Button::R1_RELEASE : SDK::GUI::Button::R2_RELEASE;
    if (code == release) {
        cancel();
    }
}

void TrackHoldConfirmScreen::onIdleTimeout()
{
    // As the TouchGFX presenter: back to the action menu, not through the hold.
    cancel();
}

void TrackHoldConfirmScreen::onSuspend()
{
    // The release cannot reach this screen while the GUI is suspended (the
    // pump drops button codes until resume) and the countdown runs on the
    // wall clock, so left alone it would complete by itself on resume. A
    // suspend mid-hold therefore cancels, like a release would have.
    cancel();
}

void TrackHoldConfirmScreen::cancel()
{
    if (mFired) {
        return;
    }
    lv_anim_delete(this, nullptr);
    // Ending a period was started from the live screen: back there.
    ScreenManager::instance().goTo(mMode == Model::HoldConfirmMode::EndPeriod ? ScreenId::Track
                                                                              : ScreenId::TrackAction);
}

void TrackHoldConfirmScreen::animExecCb(void* var, int32_t value)
{
    auto* self = static_cast<TrackHoldConfirmScreen*>(var);
    if (value < 0) {
        value = 0;
    }
    self->mRing->setProgress(static_cast<uint32_t>(value) * 1000u / self->mHoldMs);

    // 0..mHoldMs maps onto 3 -> 2 -> 1; completion fires before 0 would show.
    uint32_t number = 3 - (static_cast<uint32_t>(value) / (self->mHoldMs / 3));
    if (number < 1) {
        number = 1;
    }
    self->setCountdown(number);
}

void TrackHoldConfirmScreen::animReadyCb(lv_anim_t* a)
{
    auto* self = static_cast<TrackHoldConfirmScreen*>(a->var);
    if (self->mFired) {
        return;
    }
    self->mFired = true;
    switch (self->mMode) {
        case Model::HoldConfirmMode::Finish:
            ScreenManager::instance().goTo(ScreenId::TrackSaved);
            break;
        case Model::HoldConfirmMode::EndPeriod:
            // The pause menu shows the period pop-up once the service confirms.
            self->mModel.endPeriodNow();
            ScreenManager::instance().goTo(ScreenId::TrackAction);
            break;
        default:
            ScreenManager::instance().goTo(ScreenId::TrackDiscarded);
            break;
    }
}

void TrackHoldConfirmScreen::setCountdown(uint32_t number)
{
    if (number != mShown) {
        mShown = number;
        lv_label_set_text_fmt(mNumber, "%u", static_cast<unsigned>(number));
    }
}
