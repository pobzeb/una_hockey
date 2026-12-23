/**
 ******************************************************************************
 * @file    TrackBreakScreen.hpp
 * @brief   Long rest on the bench mid-period: "Period over?". End Period ends
 *          it (as the pause menu would); Not Yet, R2 or 20 s of no answer
 *          returns to the live screen. The game keeps running meanwhile.
 ******************************************************************************
 */

#ifndef TRACK_BREAK_SCREEN_HPP
#define TRACK_BREAK_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class TrackBreakScreen : public Screen
{
public:
    explicit TrackBreakScreen(Model& model);
    ~TrackBreakScreen() override;

    void onShow() override;
    void onKey(uint8_t code) override;

protected:
    void build() override;

private:
    enum Item : uint16_t { ITEM_END = 0, ITEM_NOT_YET, ITEM_COUNT };
    static constexpr uint32_t kDismissMs = 20000;

    static void dismissCb(lv_timer_t* t);

    WheelMenu::Item mItems[ITEM_COUNT] {};
    lv_timer_t*     mDismiss = nullptr;

    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<WheelMenu>        mMenu;
};

#endif // TRACK_BREAK_SCREEN_HPP
