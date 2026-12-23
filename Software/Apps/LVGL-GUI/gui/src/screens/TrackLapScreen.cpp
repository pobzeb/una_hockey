/**
 ******************************************************************************
 * @file    TrackLapScreen.cpp
 * @brief   Lap popup (see TrackLapScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackLapScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Format.hpp"
#include "gui/Strings.hpp"

namespace
{
constexpr uint32_t kDismissMs = 5000;
} // namespace

TrackLapScreen::TrackLapScreen(Model& model)
    : Screen(model)
{
}

TrackLapScreen::~TrackLapScreen()
{
    if (mDismiss) {
        lv_timer_delete(mDismiss);
    }
}

void TrackLapScreen::build()
{
    using F = Theme::Font;
    Theme::label(mRoot, F::Medium25, "Ended", 0, 58, 240);
    Theme::hline(mRoot, 35, 96, 170);
    Theme::label(mRoot, F::Italic18, "Shifts", 18, 104, 100);
    mShifts = Theme::label(mRoot, F::SemiBold40, "0", 18, 126, 100);
    Theme::vline(mRoot, 119, 104, 70);
    Theme::label(mRoot, F::Italic18, "Time", 122, 104, 100);
    mTime = Theme::label(mRoot, F::SemiBold40, "0:00", 122, 126, 100);
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Period");
}

void TrackLapScreen::onShow()
{
    showLap();

    mDismiss = lv_timer_create(&TrackLapScreen::dismissCb, kDismissMs, this);
    lv_timer_set_repeat_count(mDismiss, 1);
}

void TrackLapScreen::onLapChanged(uint8_t /*lapEnd*/)
{
    showLap();
    if (mDismiss) {
        lv_timer_reset(mDismiss);
    }
}

void TrackLapScreen::showLap()
{
    mModel.takePopup(Model::Popup::Lap);
    mModel.resetIdleTimer();

    const Model::LapInfo& lap = mModel.getLap();
    char buf[24];

    Fmt::periodName(buf, sizeof(buf), lap.num);
    mTitle->setText(buf);
    Fmt::count(buf, sizeof(buf), lap.shifts);
    lv_label_set_text(mShifts, buf);
    Fmt::shortTime(buf, sizeof(buf), lap.time);
    lv_label_set_text(mTime, buf);
}

void TrackLapScreen::dismissCb(lv_timer_t* t)
{
    auto* self = static_cast<TrackLapScreen*>(lv_timer_get_user_data(t));
    self->mDismiss = nullptr;   // one-shot: LVGL deletes the timer after this call
    // End of regulation or of an overtime: ask about (another) overtime.
    // Otherwise the pause menu, which offers to start the next period.
    if (self->mModel.periodsEnded() >= App::Game::kRegulationPeriods) {
        ScreenManager::instance().goTo(ScreenId::TrackOvertime);
    } else {
        ScreenManager::instance().goTo(self->mModel.isLapFromPauseMenu() ? ScreenId::TrackAction
                                                                          : ScreenId::Track);
    }
}

void TrackLapScreen::onHide()
{
    mModel.setLapFromPauseMenu(false);
}
