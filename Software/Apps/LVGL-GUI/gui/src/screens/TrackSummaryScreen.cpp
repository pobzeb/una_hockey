/**
 ******************************************************************************
 * @file    TrackSummaryScreen.cpp
 * @brief   Game summary (see TrackSummaryScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackSummaryScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Format.hpp"
#include "gui/Strings.hpp"

using namespace SDK::GUI;
using F = Theme::Font;

namespace
{
// Rows between the title and the bottom of the round display: three in
// SemiBold 30, or four in SemiBold 25.
constexpr int32_t kRowY3[3]     = { 52, 102, 152 };
constexpr int32_t kRowLineY3[2] = { 96, 146 };
constexpr int32_t kRowY4[4]     = { 48, 86, 124, 162 };
constexpr int32_t kRowLineY4[3] = { 80, 118, 156 };

void setDash(lv_obj_t* label)
{
    lv_label_set_text(label, Strings::kNoValue);
}

void setDuration(lv_obj_t* label, uint32_t sec)
{
    char buf[16];
    if (sec == 0) {
        setDash(label);
        return;
    }
    Fmt::mmss(buf, sizeof(buf), sec);
    lv_label_set_text(label, buf);
}

void setBpm(lv_obj_t* label, float bpm)
{
    char buf[16];
    Fmt::heartRate(buf, sizeof(buf), bpm);
    lv_label_set_text(label, buf);
}
} // namespace

TrackSummaryScreen::TrackSummaryScreen(Model& model)
    : Screen(model)
{
}

void TrackSummaryScreen::build()
{
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::NONE, Widgets::Buttons::NONE);
    mIndicator = std::make_unique<Widgets::ScrollIndicator>(mRoot, Widgets::ScrollIndicator::kSmall);
    mIndicator->setCount(4);

    static const char* const kGame[]   = { "TIME", "SHIFTS", "ICE TIME", "KCAL" };
    static const char* const kShifts[] = { "AVG", "LONGEST", "RECOVERY" };
    static const char* const kHeart[]  = { "AVG HR", "MAX HR", "SHIFT PEAK" };
    static const char* const kSkate[]  = { "DISTANCE", "FASTEST", "UNITS" };

    buildFacePeriods();
    buildRows(FACE_SKATE, "SKATING", 3, kSkate, mSkate);
    buildRows(FACE_HEARTRATE, "HEART RATE", 3, kHeart, mHeart);
    buildFaceImpacts();
    buildRows(FACE_SHIFTS, "SHIFTS", 3, kShifts, mShifts);
    buildRows(FACE_GAME, "GAME", 4, kGame, mGame);
}

lv_obj_t* TrackSummaryScreen::buildRows(Face face, const char* title, uint8_t rows,
                                        const char* const captions[], lv_obj_t* values[])
{
    const bool four = rows >= 4;
    rows = four ? 4 : 3;
    const int32_t* rowY  = four ? kRowY4 : kRowY3;
    const int32_t* lineY = four ? kRowLineY4 : kRowLineY3;
    const F valueFont    = four ? F::SemiBold25 : F::SemiBold30;
    const int32_t capDy  = four ? 7 : 12;

    lv_obj_t* f = mFaces[face] = Theme::container(mRoot, 0, 0, 240, 240);
    for (uint8_t r = 0; r < rows; ++r) {
        Theme::label(f, F::Medium18, captions[r], 14, rowY[r] + capDy, 96, LV_TEXT_ALIGN_RIGHT);
        values[r] = Theme::label(f, valueFont, Strings::kNoValue, 117, rowY[r], 112,
                                 LV_TEXT_ALIGN_LEFT);
        if (r + 1 < rows) {
            Theme::hline(f, 25, lineY[r], 190);
        }
    }
    mTitles[face] = std::make_unique<Widgets::Title>(f, title);
    return f;
}

void TrackSummaryScreen::buildFaceImpacts()
{
    lv_obj_t* f = mFaces[FACE_IMPACTS] = Theme::container(mRoot, 0, 0, 240, 240);
    // Three columns: falls, hits, shots.
    Theme::label(f, F::Medium18, "FALLS", 18, 84, 68);
    mFalls = Theme::label(f, F::SemiBold40, "0", 18, 110, 68);
    Theme::vline(f, 86, 82, 80);
    Theme::label(f, F::Medium18, "HITS", 86, 84, 68);
    mHits = Theme::label(f, F::SemiBold40, "0", 86, 110, 68);
    Theme::vline(f, 154, 82, 80);
    Theme::label(f, F::Medium18, "SHOTS", 154, 84, 68);
    mShots = Theme::label(f, F::SemiBold40, "0", 154, 110, 68);
    mTitles[FACE_IMPACTS] = std::make_unique<Widgets::Title>(f, "IMPACTS");
}

void TrackSummaryScreen::buildFacePeriods()
{
    lv_obj_t* f = mFaces[FACE_PERIODS] = Theme::container(mRoot, 0, 0, 240, 240);
    Theme::label(f, F::Regular16, "#",      18,  58, 36, LV_TEXT_ALIGN_RIGHT);
    Theme::label(f, F::Regular16, "Time",   62,  58, 54, LV_TEXT_ALIGN_LEFT, Color::CYAN_PURE);
    Theme::label(f, F::Regular16, "Shifts", 118, 58, 50, LV_TEXT_ALIGN_LEFT);
    Theme::label(f, F::Regular16, "Ice",    170, 58, 46, LV_TEXT_ALIGN_LEFT);
    Theme::hline(f, 25, 80, 190);
    for (uint8_t r = 0; r < kPeriodRows; ++r) {
        const int32_t y = 86 + r * 24;
        mPeriodRows[r][0] = Theme::label(f, F::Regular18, "", 18,  y, 36, LV_TEXT_ALIGN_RIGHT);
        mPeriodRows[r][1] = Theme::label(f, F::Regular18, "", 62,  y, 54, LV_TEXT_ALIGN_LEFT, Color::CYAN_PURE);
        mPeriodRows[r][2] = Theme::label(f, F::Regular18, "", 118, y, 50, LV_TEXT_ALIGN_LEFT);
        mPeriodRows[r][3] = Theme::label(f, F::Regular18, "", 170, y, 50, LV_TEXT_ALIGN_LEFT);
    }
    mTitles[FACE_PERIODS] = std::make_unique<Widgets::Title>(f, "PERIODS");
}

void TrackSummaryScreen::onShow()
{
    mModel.resetIdleTimer();
    mIsImperial = mModel.isUnitsImperial();
    mHistory    = mModel.isHistoryView();
    mPaused     = !mHistory && mModel.isTrackPaused();
    mHasSkate   = false;
    mHasPeriods = false;
    if (mModel.isTrackSummaryAvailable()) {
        setSummary(mModel.getTrackSummary());
    }
    if (mHistory) {
        // The game face is titled with the game's date, e.g. "DEC 22".
        static const char* const kMon[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                              "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
        const CustomMessage::HistoryEntry& e = mModel.historyEntry(mModel.historyIndex());
        snprintf(mDateTitle, sizeof(mDateTitle), "%s %u",
                 (e.month >= 1 && e.month <= 12) ? kMon[e.month - 1] : "GAME",
                 static_cast<unsigned>(e.day));
        mTitles[FACE_GAME]->setText(mDateTitle);
    }
    // History and paused: back with R2. After a save R1 leaves.
    if (mPaused || mHistory) {
        mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                      Widgets::Buttons::NONE, Widgets::Buttons::AMBER);
    } else {
        mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                      Widgets::Buttons::AMBER, Widgets::Buttons::NONE);
    }
    updateIndicator();
    showFace(FACE_GAME);
}

void TrackSummaryScreen::updateIndicator()
{
    uint16_t count = 0;
    for (uint8_t i = 0; i < FACE_COUNT; ++i) {
        count += hasFace(i) ? 1 : 0;
    }
    mIndicator->setCount(count);
}

void TrackSummaryScreen::onActivitySummary(const ActivitySummary& summary)
{
    // A History game arrives after the screen is up.
    setSummary(summary);
    updateIndicator();
    showFace(hasFace(mFace) ? mFace : FACE_GAME);
}

void TrackSummaryScreen::setSummary(const ActivitySummary& s)
{
    char buf[24];

    Fmt::mmss(buf, sizeof(buf), static_cast<uint32_t>(s.time));
    lv_label_set_text(mGame[0], buf);
    Fmt::count(buf, sizeof(buf), s.shifts);
    lv_label_set_text(mGame[1], buf);
    Fmt::mmss(buf, sizeof(buf), s.iceTimeSec);
    lv_label_set_text(mGame[2], buf);
    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(s.calories > 0.0f ? s.calories + 0.5f : 0.0f));
    lv_label_set_text(mGame[3], buf);

    setDuration(mShifts[0], s.avgShiftSec);
    setDuration(mShifts[1], s.longestShiftSec);
    if (s.avgRecoveryBpm > 0) {
        snprintf(buf, sizeof(buf), "-%u", static_cast<unsigned>(s.avgRecoveryBpm));
        lv_label_set_text(mShifts[2], buf);
    } else {
        setDash(mShifts[2]);
    }

    Fmt::count(buf, sizeof(buf), s.falls);
    lv_label_set_text(mFalls, buf);
    Fmt::count(buf, sizeof(buf), s.hits);
    lv_label_set_text(mHits, buf);
    Fmt::count(buf, sizeof(buf), s.shots);
    lv_label_set_text(mShots, buf);

    setBpm(mHeart[0], s.hrAvg);
    setBpm(mHeart[1], s.hrMax);
    setBpm(mHeart[2], static_cast<float>(s.maxShiftPeakHr));

    mHasSkate = s.distance > 0.0f;
    Fmt::distanceTotal(buf, sizeof(buf), Fmt::distUnits(s.distance, mIsImperial));
    lv_label_set_text(mSkate[0], buf);
    Fmt::speed(buf, sizeof(buf), s.speedMax, mIsImperial);
    lv_label_set_text(mSkate[1], buf);
    snprintf(buf, sizeof(buf), "%s", mIsImperial ? "mph" : "km/h");
    lv_label_set_text(mSkate[2], buf);

    // Periods: the last kPeriodRows (a game rarely has more than three).
    const size_t n     = s.periods.size();
    const size_t first = n > kPeriodRows ? n - kPeriodRows : 0;
    mHasPeriods = n > 0;
    for (uint8_t r = 0; r < kPeriodRows; ++r) {
        const size_t idx = first + r;
        if (idx >= n) {
            for (uint8_t c = 0; c < kPeriodCols; ++c) {
                lv_label_set_text(mPeriodRows[r][c], "");
            }
            continue;
        }
        const PeriodSummary& p = s.periods[idx];
        Fmt::periodName(buf, sizeof(buf), static_cast<uint32_t>(idx + 1), true);
        lv_label_set_text(mPeriodRows[r][0], buf);
        Fmt::mmss(buf, sizeof(buf), static_cast<uint32_t>(p.duration));
        lv_label_set_text(mPeriodRows[r][1], buf);
        Fmt::count(buf, sizeof(buf), p.shifts);
        lv_label_set_text(mPeriodRows[r][2], buf);
        Fmt::mmss(buf, sizeof(buf), p.iceTimeSec);
        lv_label_set_text(mPeriodRows[r][3], buf);
    }
}

bool TrackSummaryScreen::hasFace(uint8_t face) const
{
    switch (face) {
        case FACE_SKATE:   return mHasSkate;
        case FACE_PERIODS: return mHasPeriods;
        default:           return face < FACE_COUNT;
    }
}

void TrackSummaryScreen::showFace(uint8_t face)
{
    mFace = face;
    uint16_t index = 0;
    for (uint8_t i = 0; i < FACE_COUNT; ++i) {
        if (i == face) {
            lv_obj_remove_flag(mFaces[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(mFaces[i], LV_OBJ_FLAG_HIDDEN);
        }
        if (i < face && hasFace(i)) {
            ++index;
        }
    }
    mIndicator->setActive(index);
}

void TrackSummaryScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L2:
            for (uint8_t f = mFace + 1; f < FACE_COUNT; ++f) {
                if (hasFace(f)) {
                    showFace(f);
                    break;
                }
            }
            break;

        case Btn::L1:
            for (int f = static_cast<int>(mFace) - 1; f >= 0; --f) {
                if (hasFace(static_cast<uint8_t>(f))) {
                    showFace(static_cast<uint8_t>(f));
                    break;
                }
            }
            break;

        case Btn::R1:
            if (!mPaused && !mHistory) {
                backToTrack();
            }
            break;

        case Btn::R2:
            if (mHistory) {
                ScreenManager::instance().goTo(ScreenId::History);
            } else if (mPaused) {
                backToTrack();
            }
            break;

        default:
            break;
    }
}

void TrackSummaryScreen::backToTrack()
{
    if (mModel.isTrackPaused()) {
        ScreenManager::instance().goTo(ScreenId::TrackAction);
    } else {
        mModel.exitApp();
    }
}
