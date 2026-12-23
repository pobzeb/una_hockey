/**
 ******************************************************************************
 * @file    TrackOvertimeScreen.hpp
 * @brief   Asked when regulation (or an overtime) ends: start an overtime
 *          period, or end the game (hold R1 to save). R2 goes to the pause
 *          menu instead. The game stays paused until one is chosen.
 ******************************************************************************
 */

#ifndef TRACK_OVERTIME_SCREEN_HPP
#define TRACK_OVERTIME_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class TrackOvertimeScreen : public Screen
{
public:
    explicit TrackOvertimeScreen(Model& model);

    void onShow() override;
    void onKey(uint8_t code) override;

protected:
    void build() override;

private:
    enum Item : uint16_t { ITEM_START = 0, ITEM_END, ITEM_COUNT };

    WheelMenu::Item mItems[ITEM_COUNT] {};
    char            mStartText[16] {};   ///< "Start OT", "Start OT 2", ...

    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<WheelMenu>        mMenu;
};

#endif // TRACK_OVERTIME_SCREEN_HPP
