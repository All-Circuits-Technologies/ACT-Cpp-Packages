// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_clock.cpp
 * @brief Unit tests of Clock that every port must pass: a clock of std::chrono, which never goes
 *        back.
 */

#include "act_os/clock.hpp"

#include "test_threads.hpp"

#include <atomic>
#include <chrono>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    TEST(ClockTest, IsAChronoClock)
    {
        static_assert(std::chrono::is_clock_v<Clock>);
        static_assert(std::is_same_v<Clock::duration, std::chrono::microseconds>);
        static_assert(Clock::is_steady);
        static_assert(Clock::PRECISION > Clock::duration::zero());
    }

    TEST(ClockTest, NeverGoesBack)
    {
        constexpr int threadsNb = 4;
        constexpr int readsNb = 10000;
        std::atomic<int> backsNb = 0;

        RunInThreads(threadsNb, [&backsNb]() {
            Clock::time_point previous = Clock::now();
            for (int count = 0; count < readsNb; ++count)
            {
                const Clock::time_point current = Clock::now();
                if (current < previous)
                {
                    ++backsNb;
                }
                previous = current;
            }
        });

        EXPECT_EQ(backsNb, 0);
    }

    TEST(ClockTest, Moves)
    {
        constexpr int sleepMs = 20;
        const Clock::time_point before = Clock::now();

        SleepMs(sleepMs);

        EXPECT_GE(Clock::now() - before, std::chrono::milliseconds(sleepMs));
    }

} // namespace
} // namespace act::os
