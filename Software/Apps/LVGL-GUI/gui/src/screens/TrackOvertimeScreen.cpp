/**
 ******************************************************************************
 * @file    TrackOvertimeScreen.cpp
 * @brief   Overtime question (see TrackOvertimeScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackOvertimeScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/Format.hpp"

using Style = WheelMenu::Item::Style;

TrackOvertimeScreen::TrackOvertimeScreen(Model& model)
    : Screen(model)
{
}

void TrackOvertimeScreen::build()
{
    snprintf(mStartText, sizeof(mStartText), "Start OT");
    mItems[ITEM_START] = { Style::Simple, mStartText };
    mItems[ITEM_END]   = { Style::Simple, "End Game" };
    mMenu    = std::make_unique<WheelMenu>(mRoot, mItems, ITEM_COUNT);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    mTitle   = std::make_unique<Widgets::Title>(mRoot, "OVERTIME?");
}

void TrackOvertimeScreen::onShow()
{
    char name[12];
    Fmt::periodName(name, sizeof(name), mModel.periodsEnded() + 1u);
    snprintf(mStartText, sizeof(mStartText), "Start %s", name);
    mMenu->refresh();
    mMenu->select(ITEM_START);
    mModel.resetIdleTimer();
}

void TrackOvertimeScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;

        // End Game saves with the same hold-to-confirm as Save & End; a
        // release before it completes lands in the pause menu.
        case Btn::R1_PRESS:
            if (mMenu->selected() == ITEM_END) {
                mModel.menu().track.action.set(App::MenuNav::TrackView::Action::ID_SAVE);
                mModel.setHoldConfirmMode(Model::HoldConfirmMode::Finish);
                ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
            }
            break;

        case Btn::R1:
            if (mMenu->selected() == ITEM_START) {
                mModel.trackResume();
                ScreenManager::instance().goTo(ScreenId::Track);
            }
            break;

        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::TrackAction);
            break;

        default:
            break;
    }
}
