// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_clock_freertos.cpp
 * @brief Unit tests of what only the FreeRTOS port of Clock promises: use in an interrupt and
 * before the scheduler starts, and 64 bits across the overflow of the tick count.
 */

#include "act_os/clock.hpp"

#include "early_mutexes.hpp"
#include "fake_interrupt.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <chrono>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    /** @brief The time of the first tick count after the overflow */
    constexpr Clock::duration OVERFLOW_TIME =
        static_cast<Clock::rep>(TickType_t{0} - configINITIAL_TICK_COUNT) * Clock::PRECISION;

    /** @brief How long the tests may wait for the overflow */
    constexpr std::chrono::seconds MOST_WAIT(5);

    static_assert(OVERFLOW_TIME > Clock::duration::zero() && OVERFLOW_TIME <= MOST_WAIT,
                  "the tests start close to the overflow of the tick count, and pass it");

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only from the EXPECT macros
    TEST(ClockFreertosTest, FromAnInterruptAndBeforeTheScheduler)
    {
        Clock::time_point inInterrupt;
        bool isMaskedBefore = false;
        bool isMaskedAfter = true;

        const Clock::time_point before = Clock::now();
        RunAsInterrupt([&inInterrupt, &isMaskedBefore, &isMaskedAfter]() {
            isMaskedBefore = IsTickMasked();
            inInterrupt = Clock::now();
            isMaskedAfter = IsTickMasked();
        });
        const Clock::time_point after = Clock::now();

        // Its zero is the start of the program
        EXPECT_EQ(EARLY_TIME, Clock::time_point());
        EXPECT_EQ(IS_MASKED_AFTER_EARLY_TIME, IS_MASKED_BEFORE_EARLY_TIME);
        EXPECT_LE(EARLY_TIME, before);
        EXPECT_LE(before, inInterrupt);
        EXPECT_LE(inInterrupt, after);
        EXPECT_EQ(isMaskedAfter, isMaskedBefore);
        EXPECT_FALSE(IsTickMasked());
    }

    TEST(ClockFreertosTest, PassesTheOverflowOfTheTicks)
    {
        Clock::time_point previous = Clock::now();
        int backsNb = 0;

        // Until the count has passed its overflow, unless an earlier test waited for it
        while (xTaskGetTickCount() >= configINITIAL_TICK_COUNT)
        {
            vTaskDelay(1);
            const Clock::time_point current = Clock::now();
            backsNb += current < previous ? 1 : 0;
            previous = current;
        }
        const TickType_t count = xTaskGetTickCount();
        const Clock::time_point after = Clock::now();

        EXPECT_EQ(backsNb, 0);
        EXPECT_GE(after, previous);
        // The count, extended. A tick may come between the two readings
        const Clock::duration expected = OVERFLOW_TIME + count * Clock::PRECISION;
        EXPECT_GE(after.time_since_epoch(), expected);
        EXPECT_LE(after.time_since_epoch(), expected + Clock::PRECISION);
    }

} // namespace
} // namespace act::os
