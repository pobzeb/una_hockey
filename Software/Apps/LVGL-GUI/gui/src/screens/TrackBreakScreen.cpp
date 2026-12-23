/**
 ******************************************************************************
 * @file    TrackBreakScreen.cpp
 * @brief   "Period over?" prompt (see TrackBreakScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackBreakScreen.hpp"
#include "gui/screens/ScreenManager.hpp"

using Style = WheelMenu::Item::Style;

TrackBreakScreen::TrackBreakScreen(Model& model)
    : Screen(model)
{
}

TrackBreakScreen::~TrackBreakScreen()
{
    if (mDismiss) {
        lv_timer_delete(mDismiss);
    }
}

void TrackBreakScreen::build()
{
    mItems[ITEM_END]     = { Style::Simple, "End Period" };
    mItems[ITEM_NOT_YET] = { Style::Simple, "Not Yet" };
    mMenu    = std::make_unique<WheelMenu>(mRoot, mItems, ITEM_COUNT);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    mTitle   = std::make_unique<Widgets::Title>(mRoot, "PERIOD OVER?");
}

void TrackBreakScreen::onShow()
{
    mModel.takePopup(Model::Popup::Break);
    mMenu->select(ITEM_END);
    mModel.resetIdleTimer();
    mDismiss = lv_timer_create(&TrackBreakScreen::dismissCb, kDismissMs, this);
    lv_timer_set_repeat_count(mDismiss, 1);
}

void TrackBreakScreen::dismissCb(lv_timer_t* t)
{
    auto* self = static_cast<TrackBreakScreen*>(lv_timer_get_user_data(t));
    self->mDismiss = nullptr;   // one-shot: LVGL deletes it after this call
    ScreenManager::instance().goTo(ScreenId::Track);
}

void TrackBreakScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (mDismiss) {
        lv_timer_reset(mDismiss);
    }
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;

        case Btn::R1:
            if (mMenu->selected() == ITEM_END) {
                // The pause menu shows the period pop-up once confirmed.
                mModel.endPeriodNow();
                ScreenManager::instance().goTo(ScreenId::TrackAction);
            } else {
                ScreenManager::instance().goTo(ScreenId::Track);
            }
            break;

        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Track);
            break;

        default:
            break;
    }
}
