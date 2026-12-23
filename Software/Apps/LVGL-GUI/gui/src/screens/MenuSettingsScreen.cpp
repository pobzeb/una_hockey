/**
 ******************************************************************************
 * @file    MenuSettingsScreen.cpp
 * @brief   Settings menu (see MenuSettingsScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/MenuSettingsScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/Assets.hpp"
#include "gui/Format.hpp"

using Style = WheelMenu::Item::Style;

MenuSettingsScreen::MenuSettingsScreen(Model& model)
    : Screen(model)
{
}

void MenuSettingsScreen::build()
{
    mItems[Menu::ID_SHIFT_ALERT] = { Style::Tip, "Shift Alert", nullptr, &poppins_semibold_25 };
    mItems[Menu::ID_SHIFT_ALERT].tip = mShiftTip;
    mItems[Menu::ID_BREAK_ALERT] = { Style::Tip, "Break Alert", nullptr, &poppins_semibold_25 };
    mItems[Menu::ID_BREAK_ALERT].tip = mBreakTip;
    mItems[Menu::ID_IMPACT_LOG]  = { Style::Toggle, "Impact\nLog", "Impact Log", &poppins_semibold_25 };
    mItems[Menu::ID_PHONE_NOTIF] = { Style::Toggle, "Phone\nNotif.", "Phone Notif.", &poppins_semibold_25 };

    mMenu      = std::make_unique<WheelMenu>(mRoot, mItems, Menu::ID_COUNT);
    mButtons   = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    mTitle     = std::make_unique<Widgets::Title>(mRoot, "SETTINGS");
    mSensorRow = std::make_unique<Widgets::SensorStatusRow>(mRoot, 0, 52, 240, 24);
}

void MenuSettingsScreen::onShow()
{
    mMenu->select(mModel.menu().settings.get());
    mModel.resetIdleTimer();
    onSettings(mModel.getSettings());
    onGpsFix(mModel.hasGpsFix());
    onAccessoryStatus(mModel.getAccessoryState(), "");
}

void MenuSettingsScreen::onHide()
{
    mModel.menu().settings.set(mMenu->selected());
}

void MenuSettingsScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;
        case Btn::R1: {
            const uint16_t sel = mMenu->selected();
            if (sel == Menu::ID_SHIFT_ALERT) {
                ScreenManager::instance().goTo(ScreenId::MenuShiftAlert);
                break;
            }
            if (sel == Menu::ID_BREAK_ALERT) {
                ScreenManager::instance().goTo(ScreenId::MenuBreakAlert);
                break;
            }
            Settings sett = mModel.getSettings();
            if (sel == Menu::ID_IMPACT_LOG) {
                sett.impactLogEn = !sett.impactLogEn;
            } else {
                sett.phoneNotifEn = !sett.phoneNotifEn;
            }
            mModel.saveSettings(sett);
            onSettings(sett);
        } break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Main);
            break;
        default:
            break;
    }
}

void MenuSettingsScreen::onSettings(const Settings& settings)
{
    Fmt::shiftAlert(mShiftTip, sizeof(mShiftTip), settings.shiftAlertId);
    Fmt::breakAlert(mBreakTip, sizeof(mBreakTip), settings.breakAlertId);
    mItems[Menu::ID_IMPACT_LOG].toggleState  = settings.impactLogEn;
    mItems[Menu::ID_PHONE_NOTIF].toggleState = settings.phoneNotifEn;
    mMenu->refresh();
}

void MenuSettingsScreen::onGpsFix(bool acquired)
{
    mSensorRow->setGps(Widgets::SensorStatusRow::gpsState(acquired));
}

void MenuSettingsScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrState(state));
}
