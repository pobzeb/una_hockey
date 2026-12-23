/**
 ******************************************************************************
 * @file    HistoryScreen.cpp
 * @brief   Saved games list (see HistoryScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/HistoryScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"

#include <cstdio>

namespace
{
const char* const kMonths[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
} // namespace

HistoryScreen::HistoryScreen(Model& model)
    : Screen(model)
{
}

void HistoryScreen::build()
{
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::NONE, Widgets::Buttons::WHITE);
    mMessage = Theme::label(mRoot, Theme::Font::Medium25, "Loading...", 20, 104, 200);
    mTitle   = std::make_unique<Widgets::Title>(mRoot, "HISTORY");
}

void HistoryScreen::onShow()
{
    mModel.resetIdleTimer();
    if (mModel.isHistoryView() && mModel.historyReady()) {
        // Back from a game's summary: the list is still loaded.
        const uint8_t back = mModel.historyIndex();
        mModel.closeHistory();
        showList(back);
    } else {
        mModel.closeHistory();
        mModel.requestHistory();
    }
}

void HistoryScreen::onHistoryList()
{
    showList(0);
}

void HistoryScreen::showList(uint8_t select)
{
    const uint8_t n = mModel.historyCount();
    if (n == 0) {
        lv_label_set_text(mMessage, "No saved\ngames yet");
        return;
    }
    lv_obj_add_flag(mMessage, LV_OBJ_FLAG_HIDDEN);

    for (uint8_t i = 0; i < n && i < kMax; ++i) {
        const CustomMessage::HistoryEntry& e = mModel.historyEntry(i);
        const char* mon = (e.month >= 1 && e.month <= 12) ? kMonths[e.month - 1] : "?";
        snprintf(mDates[i], sizeof(mDates[i]), "%s %u", mon, static_cast<unsigned>(e.day));
        snprintf(mTips[i], sizeof(mTips[i]), "%u shifts, %u min",
                 static_cast<unsigned>(e.shifts), static_cast<unsigned>((e.durationSec + 30u) / 60u));
        mItems[i]       = WheelMenu::Item{};
        mItems[i].style = WheelMenu::Item::Style::Tip;
        mItems[i].text  = mDates[i];
        mItems[i].tip   = mTips[i];
    }
    if (!mMenu) {
        mMenu = std::make_unique<WheelMenu>(mRoot, mItems, n);
        mMenu->setCircular(false);
        // Keep the title and button hints above the list.
        mTitle.reset();
        mButtons.reset();
        mButtons = std::make_unique<Widgets::Buttons>(mRoot);
        mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                      Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
        mTitle = std::make_unique<Widgets::Title>(mRoot, "HISTORY");
    }
    mMenu->select(select < n ? select : 0);
}

void HistoryScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: if (mMenu) { mMenu->prev(); } break;
        case Btn::L2: if (mMenu) { mMenu->next(); } break;
        case Btn::R1:
            if (mMenu) {
                mModel.openHistory(static_cast<uint8_t>(mMenu->selected()));
                ScreenManager::instance().goTo(ScreenId::TrackSummary);
            }
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Main);
            break;
        default:
            break;
    }
}
