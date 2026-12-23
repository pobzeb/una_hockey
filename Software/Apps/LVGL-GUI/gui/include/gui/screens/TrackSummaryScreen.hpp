/**
 ******************************************************************************
 * @file    TrackSummaryScreen.hpp
 * @brief   Game summary, browsed with L1/L2: game (time, shifts, ice time,
 *          calories), shifts (average, longest, recovery), impacts (falls,
 *          hits), heart rate, skating (with GPS distance) and the periods.
 *
 * Derived from the UNA SDK's RunLVGL example TrackSummaryScreen. Reached from
 * the action menu while paused (R2 returns there), after a save (R1 leaves
 * the app), or from History (R2 returns to the list; the game face is titled
 * with the game's date).
 ******************************************************************************
 */

#ifndef TRACK_SUMMARY_SCREEN_HPP
#define TRACK_SUMMARY_SCREEN_HPP

#include <memory>
#include <vector>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class TrackSummaryScreen : public Screen
{
public:
    explicit TrackSummaryScreen(Model& model);

    void onShow() override;
    void onKey(uint8_t code) override;
    void onActivitySummary(const ActivitySummary& summary) override;

protected:
    void build() override;

private:
    enum Face : uint8_t { FACE_GAME = 0, FACE_SHIFTS, FACE_IMPACTS, FACE_HEARTRATE,
                          FACE_SKATE, FACE_PERIODS, FACE_COUNT };

    static constexpr uint8_t kRows        = 4;   ///< most caption/value rows on a face
    static constexpr uint8_t kPeriodRows  = 5;   ///< period rows on screen
    static constexpr uint8_t kPeriodCols  = 4;   ///< number, time, shifts, ice

    /// A face of @p rows (3 or 4) caption/value rows; fills @p values.
    lv_obj_t* buildRows(Face face, const char* title, uint8_t rows, const char* const captions[],
                        lv_obj_t* values[]);
    void buildFaceImpacts();
    void buildFacePeriods();

    void setSummary(const ActivitySummary& s);
    void updateIndicator();
    bool hasFace(uint8_t face) const;
    void showFace(uint8_t face);
    void backToTrack();

    lv_obj_t* mFaces[FACE_COUNT] = {};
    lv_obj_t* mGame[kRows]   = {};
    lv_obj_t* mShifts[kRows] = {};
    lv_obj_t* mHeart[kRows]  = {};
    lv_obj_t* mSkate[kRows]  = {};
    lv_obj_t* mFalls = nullptr;
    lv_obj_t* mHits  = nullptr;
    lv_obj_t* mShots = nullptr;
    lv_obj_t* mPeriodRows[kPeriodRows][kPeriodCols] = {};

    std::unique_ptr<Widgets::Buttons>         mButtons;
    std::unique_ptr<Widgets::ScrollIndicator> mIndicator;
    std::unique_ptr<Widgets::Title>           mTitles[FACE_COUNT];

    uint8_t mFace       = FACE_GAME;
    bool    mIsImperial = false;
    bool    mPaused     = false;
    bool    mHasSkate   = false;
    bool    mHasPeriods = false;
    bool    mHistory    = false;
    char    mDateTitle[16] {};
};

#endif // TRACK_SUMMARY_SCREEN_HPP
