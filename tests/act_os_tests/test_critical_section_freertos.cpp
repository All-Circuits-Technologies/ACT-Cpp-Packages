// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_critical_section_freertos.cpp
 * @brief Unit tests of what only the FreeRTOS port of CriticalSection promises: use in an interrupt
 *        and before the scheduler starts.
 */

#include "act_os/critical_section.hpp"

#include "early_mutexes.hpp"
#include "fake_interrupt.hpp"
#include "test_threads.hpp"

#include <atomic>
#include <chrono>
#include <mutex>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    static_assert(!CriticalSection::CAN_ALLOCATE);

    TEST(CriticalSectionFreertosTest, FromAnInterrupt)
    {
        CriticalSection section;
        int insideNb = 0;

        RunAsInterrupt([&section, &insideNb]() {
            const std::lock_guard lock(section);
            ++insideNb;
        });
        // The assertion of lock() would stop the program here if it were still held
        {
            const std::lock_guard lock(section);
            ++insideNb;
        }

        EXPECT_EQ(insideNb, 2);
    }

    TEST(CriticalSectionFreertosTest, UsedBeforeTheSchedulerStarts)
    {
        const std::lock_guard lock(EARLY_SECTION);
        EXPECT_EQ(EARLY_SECTION_USES_NB, 2);
    }

    TEST(CriticalSectionFreertosTest, NothingElseRunsWhileItIsHeld)
    {
        constexpr UBaseType_t urgentPriority = 4;
        // Several ticks, each of which would run the urgent task
        constexpr int holdMs = 5;
        CriticalSection section;
        std::atomic<bool> isOver = false;
        std::atomic<int> runsNb = 0;
        int runsWhileHeldNb = 0;

        {
            const TestTask urgent(
                [&isOver, &runsNb]() {
                    while (!isOver)
                    {
                        ++runsNb;
                        SleepMs(1);
                    }
                },
                urgentPriority);
            {
                const std::lock_guard lock(section);
                const int before = runsNb;
                const auto end =
                    std::chrono::steady_clock::now() + std::chrono::milliseconds(holdMs);
                while (std::chrono::steady_clock::now() < end)
                {
                }
                runsWhileHeldNb = runsNb - before;
            }
            const int before = runsNb;
            SleepMs(holdMs);
            EXPECT_GT(runsNb, before);
            isOver = true;
        }

        EXPECT_EQ(runsWhileHeldNb, 0);
    }

} // namespace
} // namespace act::os
