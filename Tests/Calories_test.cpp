/*******************************************************************************
 * @file   Calories_test.cpp
 * @brief  Heart-rate zone and calorie model.
 ******************************************************************************/

#include <gtest/gtest.h>

#include "Calories.hpp"

namespace
{
const uint8_t kTh[6] = { 100, 120, 140, 160, 180, 200 };
}

TEST(Calories, Zones)
{
    EXPECT_EQ(Calories::zone(0.0f, kTh, 6), 0);
    EXPECT_EQ(Calories::zone(95.0f, kTh, 6), 0);
    EXPECT_EQ(Calories::zone(101.0f, kTh, 6), 1);
    EXPECT_EQ(Calories::zone(150.0f, kTh, 6), 3);
    EXPECT_EQ(Calories::zone(255.0f, kTh, 6), 5);   // capped
}

TEST(Calories, PerSecond)
{
    // Zone 3 = 7 MET; 80 kg; an hour of it is 560 kcal.
    EXPECT_NEAR(Calories::kcalPerSecond(150.0f, kTh, 6, 80.0f) * 3600.0f, 560.0f, 0.01f);
    // No heart rate: resting MET 1.0.
    EXPECT_NEAR(Calories::kcalPerSecond(0.0f, kTh, 6, 80.0f) * 3600.0f, 80.0f, 0.01f);
    // No weight in the profile: 75 kg.
    EXPECT_NEAR(Calories::kcalPerSecond(0.0f, kTh, 6, 0.0f) * 3600.0f, 75.0f, 0.01f);
}
