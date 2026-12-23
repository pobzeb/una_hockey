/**
 ******************************************************************************
 * @file    TrackActionScreen.hpp
 * @brief   Pause menu: Resume, End Period, Summary, Save & End, Discard.
 *          Opening it pauses the game.
 ******************************************************************************
 */

#ifndef TRACK_ACTION_SCREEN_HPP
#define TRACK_ACTION_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class TrackActionScreen : public Screen
{
public:
    explicit TrackActionScreen(Model& model);

    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;

    void onTrackData(const Track::Data& data) override;
    void onLapChanged(uint8_t lapEnd) override;

protected:
    void build() override;

private:
    using Menu = App::MenuNav::TrackView::Action;

    static void carouselCb(void* user, int16_t index);
    void updateCarousel(int16_t index);

    WheelMenu::Item mItems[Menu::ID_COUNT] {};
    char            mResumeText[24] {};   ///< "Resume", or "Start Period 2" in an intermission
    Track::Data     mData {};

    std::unique_ptr<WheelMenu>               mMenu;
    std::unique_ptr<Widgets::Buttons>        mButtons;
    std::unique_ptr<Widgets::PauseIndicator> mPause;
    std::unique_ptr<Widgets::InfoCarousel>   mCarousel;
};

#endif // TRACK_ACTION_SCREEN_HPP
