/**
 ******************************************************************************
 * @file    MenuAlertValueScreen.cpp
 * @brief   Shift alert value list (see MenuAlertValueScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/MenuAlertValueScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/Format.hpp"

MenuAlertValueScreen::MenuAlertValueScreen(Model& model, bool breakAlert)
    : Screen(model)
    , mBreak(breakAlert)
    , mCount(breakAlert ? Settings::BreakAlert::ID_COUNT : kCount)
{
}

void MenuAlertValueScreen::build()
{
    for (uint16_t i = 0; i < mCount; ++i) {
        if (mBreak) {
            Fmt::breakAlert(mTexts[i], sizeof(mTexts[i]), static_cast<Settings::BreakAlert::Id>(i));
        } else {
            Fmt::shiftAlert(mTexts[i], sizeof(mTexts[i]), static_cast<AlertMenu::Id>(i));
        }
        mItems[i] = { WheelMenu::Item::Style::Simple, mTexts[i] };
    }
    mMenu    = std::make_unique<WheelMenu>(mRoot, mItems, mCount);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    mTitle   = std::make_unique<Widgets::Title>(mRoot, mBreak ? "BREAK ALERT" : "SHIFT ALERT");
}

void MenuAlertValueScreen::onShow()
{
    const Settings& s = mModel.getSettings();
    mMenu->select(static_cast<uint16_t>(mBreak ? s.breakAlertId : s.shiftAlertId));
    mModel.resetIdleTimer();
}

void MenuAlertValueScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;
        case Btn::R1: {
            Settings sett = mModel.getSettings();
            if (mBreak) {
                sett.breakAlertId = static_cast<Settings::BreakAlert::Id>(mMenu->selected());
            } else {
                sett.shiftAlertId = static_cast<AlertMenu::Id>(mMenu->selected());
            }
            mModel.saveSettings(sett);
            ScreenManager::instance().goTo(mBreak ? ScreenId::MenuBreakAlertSaved
                                                  : ScreenId::MenuShiftAlertSaved);
        } break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::MenuSettings);
            break;
        default:
            break;
    }
}
