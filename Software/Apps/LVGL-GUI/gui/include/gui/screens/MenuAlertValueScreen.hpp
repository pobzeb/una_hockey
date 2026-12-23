/**
 ******************************************************************************
 * @file    MenuAlertValueScreen.hpp
 * @brief   Alert value list: shift alert (Off, 30 s .. 2:00 min) or, with
 *          @p breakAlert, break alert (Off, 3 .. 8 min).
 ******************************************************************************
 */

#ifndef MENU_ALERT_VALUE_SCREEN_HPP
#define MENU_ALERT_VALUE_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class MenuAlertValueScreen : public Screen
{
public:
    explicit MenuAlertValueScreen(Model& model, bool breakAlert = false);

    void onShow() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override { mModel.exitApp(); }

protected:
    void build() override;

private:
    using AlertMenu = Settings::ShiftAlert;
    static constexpr uint16_t kCount = AlertMenu::ID_COUNT;
    static_assert(Settings::BreakAlert::ID_COUNT <= kCount, "break list fits");

    const bool mBreak;
    uint16_t   mCount;

    WheelMenu::Item mItems[kCount] {};
    char mTexts[kCount][16] {};

    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<WheelMenu>        mMenu;
};

#endif // MENU_ALERT_VALUE_SCREEN_HPP
