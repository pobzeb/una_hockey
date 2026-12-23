/**
 ******************************************************************************
 * @file    TrackActionScreen.cpp
 * @brief   Pause menu (see TrackActionScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackActionScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Format.hpp"

namespace
{
constexpr uint32_t kCarouselPeriodMs = 3000;
constexpr uint16_t kCarouselCount    = 5;

using Style = WheelMenu::Item::Style;
const WheelMenu::Item kItems[App::MenuNav::TrackView::Action::ID_COUNT] = {
    { Style::Simple, "Resume" },
    { Style::Simple, "End Period" },
    { Style::Simple, "Summary" },
    { Style::Simple, "Save & End" },
    { Style::Simple, "Discard" },
};
} // namespace

TrackActionScreen::TrackActionScreen(Model& model)
    : Screen(model)
{
}

void TrackActionScreen::build()
{
    for (uint16_t i = 0; i < Menu::ID_COUNT; ++i) {
        mItems[i] = kItems[i];
    }
    snprintf(mResumeText, sizeof(mResumeText), "Resume");
    mItems[Menu::ID_RESUME].text = mResumeText;
    // Surrounding item text sits 6 px higher than the default (as in the Run app).
    mMenu    = std::make_unique<WheelMenu>(mRoot, mItems, Menu::ID_COUNT, -6);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::NONE);
    mPause    = std::make_unique<Widgets::PauseIndicator>(mRoot, 200);
    mCarousel = std::make_unique<Widgets::InfoCarousel>(mRoot, 40, 0);
    mCarousel->setPeriodMs(kCarouselPeriodMs);
    mCarousel->setCallback(&TrackActionScreen::carouselCb, this);
}

void TrackActionScreen::onShow()
{
    if (mModel.isIntermission()) {
        char name[16];
        Fmt::periodName(name, sizeof(name), mModel.periodsEnded() + 1u);
        snprintf(mResumeText, sizeof(mResumeText), "Start %s", name);
    } else {
        snprintf(mResumeText, sizeof(mResumeText), "Resume");
    }
    mMenu->refresh();
    onTrackData(mModel.getTrackData());
    mModel.resetIdleTimer();
    mMenu->select(mModel.menu().track.action.get());
    mCarousel->setCount(kCarouselCount);
    mModel.trackPause();
}

void TrackActionScreen::onHide()
{
    mModel.menu().track.action.set(mMenu->selected());
}

void TrackActionScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;

        // Save & End / Discard start a hold-to-confirm the moment R1 goes
        // down; the countdown screen runs while R1 stays held.
        case Btn::R1_PRESS:
            switch (mMenu->selected()) {
                case Menu::ID_SAVE:
                    mModel.setHoldConfirmMode(Model::HoldConfirmMode::Finish);
                    ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
                    break;
                case Menu::ID_DISCARD:
                    mModel.setHoldConfirmMode(Model::HoldConfirmMode::Discard);
                    ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
                    break;
                default:
                    break;
            }
            break;

        case Btn::R1:
            switch (mMenu->selected()) {
                case Menu::ID_RESUME:
                    mModel.trackResume();
                    ScreenManager::instance().goTo(ScreenId::Track);
                    break;
                case Menu::ID_PERIOD:
                    // The period pop-up opens when the service confirms
                    // (onLapChanged); an empty period is ignored.
                    mModel.saveLap();
                    break;
                case Menu::ID_SUMMARY:
                    ScreenManager::instance().goTo(ScreenId::TrackSummary);
                    break;
                default:
                    break;
            }
            break;

        default:
            break;
    }
}

void TrackActionScreen::onLapChanged(uint8_t /*lapEnd*/)
{
    // The game stays paused: the intermission.
    mModel.setLapFromPauseMenu(true);
    mMenu->select(Menu::ID_RESUME);   // onHide() stores the selection
    ScreenManager::instance().goTo(ScreenId::TrackLap);
}

void TrackActionScreen::onTrackData(const Track::Data& data)
{
    mData = data;
    mPause->setTime(data.totalTime);
    mCarousel->refresh();
}

void TrackActionScreen::carouselCb(void* user, int16_t index)
{
    static_cast<TrackActionScreen*>(user)->updateCarousel(index);
}

void TrackActionScreen::updateCarousel(int16_t index)
{
    char buf[16];
    switch (index) {
        case 0:
            mCarousel->setTitle("SHIFTS");
            Fmt::count(buf, sizeof(buf), mData.shiftCount);
            break;
        case 1:
            mCarousel->setTitle("ICE TIME");
            Fmt::mmss(buf, sizeof(buf), mData.iceTimeSec);
            break;
        case 2:
            mCarousel->setTitle("AVG. HR");
            Fmt::heartRate(buf, sizeof(buf), mData.avgHR);
            break;
        case 3:
            mCarousel->setTitle("FALLS / HITS");
            snprintf(buf, sizeof(buf), "%u / %u", static_cast<unsigned>(mData.falls),
                     static_cast<unsigned>(mData.hits));
            break;
        case 4:
            mCarousel->setTitle("CALORIES");
            snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(mData.calories + 0.5f));
            break;
        default:
            return;
    }
    mCarousel->setValue(buf);
}
