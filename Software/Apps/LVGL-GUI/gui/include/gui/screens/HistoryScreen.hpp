/**
 ******************************************************************************
 * @file    HistoryScreen.hpp
 * @brief   Saved games, newest first (from games.csv on the watch). L1/L2
 *          move, R1 opens the game's summary, R2 goes back to the start menu.
 ******************************************************************************
 */

#ifndef HISTORY_SCREEN_HPP
#define HISTORY_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class HistoryScreen : public Screen
{
public:
    explicit HistoryScreen(Model& model);

    void onShow() override;
    void onKey(uint8_t code) override;
    void onHistoryList() override;

protected:
    void build() override;

private:
    static constexpr uint8_t kMax = CustomMessage::kHistoryMax;

    void showList(uint8_t select);

    WheelMenu::Item mItems[kMax] {};
    char            mDates[kMax][12] {};   ///< "Dec 22"
    char            mTips[kMax][24] {};    ///< "6:22 PM · 12 shifts"
    lv_obj_t*       mMessage = nullptr;    ///< "Loading..." / "No saved games yet"

    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<WheelMenu>        mMenu;
};

#endif // HISTORY_SCREEN_HPP
