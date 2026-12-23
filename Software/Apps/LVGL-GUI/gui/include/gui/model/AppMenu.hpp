/**
 ******************************************************************************
 * @file    AppMenu.hpp
 * @date    17-04-2026
 * @author  Denys Saienko <denys.saienko@droid-technologies.com>
 * @brief   Menu configuration.
 ******************************************************************************
 *
 ******************************************************************************
 */

#ifndef APP_MENU_HPP
#define APP_MENU_HPP

#include <cstdint>
#include "Settings.hpp"

// =============================================================================
// App::MenuNav  --  Navigation state with hierarchical position tracking.
//
// Usage in Model:
//   App::MenuNav::Nav mMenu {};
//   App::MenuNav::Nav& menu() { return mMenu; }
//
// Usage in Presenter:
//   activate()   -- view.setPositionId(model->menu().get());           // root level
//                  view.setPositionId(model->menu().intervals.get());  // sub-level
//                  model->menu().intervals.resetChildren();
//   deactivate() -- model->menu().set(view.getPositionId());
//                  model->menu().reset(); // full tree reset (e.g. on idle timeout)
// =============================================================================
namespace App::MenuNav
{

// -----------------------------------------------------------------------------
// Position<TMenu>
// Stores the selected index for one menu level.
// TMenu must expose ID_DEFAULT as an unscoped enum member.
// -----------------------------------------------------------------------------
template<typename TMenu>
struct Position {
    uint16_t value = static_cast<uint16_t>(TMenu::ID_DEFAULT);

    void     set(uint16_t v) { value = v; }
    uint16_t get() const     { return value; }
    void     reset()         { value = static_cast<uint16_t>(TMenu::ID_DEFAULT); }
};


// -----------------------------------------------------------------------------
// Menu descriptors
// Each struct describes one menu screen:
//   enum Id     -- ordered item list (ID_COUNT and ID_DEFAULT required)
//   kValues[]   -- optional: domain values mapped 1-to-1 to enum items
// -----------------------------------------------------------------------------

struct Root {
    enum Id { ID_START = 0, ID_HISTORY, ID_SETTINGS,
              ID_COUNT, ID_DEFAULT = ID_START };

    struct Settings {
        enum Id {
            ID_SHIFT_ALERT = 0, ID_BREAK_ALERT, ID_IMPACT_LOG, ID_PHONE_NOTIF,
            ID_COUNT, ID_DEFAULT = ID_SHIFT_ALERT
        };

        using ShiftAlert = ::Settings::ShiftAlert;
    };
};


struct TrackView {
    enum Id { ID_SHIFT = 0, ID_GAME, ID_EVENTS, ID_SKATE, ID_STATUS,
              ID_COUNT, ID_DEFAULT = ID_SHIFT };

    struct Action {
        enum Id { ID_RESUME = 0, ID_PERIOD, ID_SUMMARY, ID_SAVE, ID_DISCARD,
                  ID_COUNT, ID_DEFAULT = ID_RESUME };
    };
};


struct Nav : Position<Root> {

    struct TrackViewNav : Position<TrackView> {
        Position<TrackView::Action> action;

        void resetChildren() { action.reset(); }
        void reset()         { Position<TrackView>::reset(); resetChildren(); }
    };

    TrackViewNav               track;      // TrackView page + nested TrackAction
    Position<Root::Settings>   settings;

    void resetChildren() { track.reset(); settings.reset(); }
    void reset()         { Position<Root>::reset(); resetChildren(); }
};

} // namespace App::MenuNav

#endif // APP_MENU_HPP
