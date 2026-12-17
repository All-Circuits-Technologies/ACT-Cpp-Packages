// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_critical_section.cpp
 * @brief Unit tests of CriticalSection that every port must pass: mutual exclusion between threads,
 *        one inside another, and use before main.
 */

#include "act_os/critical_section.hpp"

#include "test_threads.hpp"

#include <mutex>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    /** @brief Takes a critical section in its constructor */
    struct LocksWhenConstructed
    {
        explicit LocksWhenConstructed(CriticalSection &section)
        {
            const std::lock_guard lock(section);
        }
    };

    // constinit: ready before the constructor of any global, in any file
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): what the test is about
    constinit CriticalSection GLOBAL_SECTION;
    const LocksWhenConstructed GLOBAL_USER(GLOBAL_SECTION);

    /** @brief Take and give back a critical section from another thread, which waits if it is held
     */
    void UseFromAnotherThread(CriticalSection &section)
    {
        RunInThreads(1, [&section]() { const std::lock_guard lock(section); });
    }

    TEST(CriticalSectionTest, CountsWithoutLossBetweenThreads)
    {
        constexpr int threadsNb = 4;
        constexpr int incrementsNb = 50000;
        CriticalSection section;
        long counter = 0;

        RunInThreads(threadsNb, [&section, &counter]() {
            for (int count = 0; count < incrementsNb; ++count)
            {
                const std::lock_guard lock(section);
                ++counter;
            }
        });

        EXPECT_EQ(counter, 200000);
    }

    TEST(CriticalSectionTest, TwoCanBeNested)
    {
        CriticalSection outer;
        CriticalSection inner;
        int insideNb = 0;

        {
            const std::lock_guard outerLock(outer);
            {
                const std::lock_guard innerLock(inner);
                ++insideNb;
            }
            ++insideNb;
        }

        UseFromAnotherThread(outer);
        UseFromAnotherThread(inner);
        EXPECT_EQ(insideNb, 2);
    }

    TEST(CriticalSectionTest, UsableBeforeMain)
    {
        UseFromAnotherThread(GLOBAL_SECTION);
        SUCCEED();
    }

    TEST(CriticalSectionTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<CriticalSection>);
        static_assert(!std::is_copy_assignable_v<CriticalSection>);
        static_assert(!std::is_move_constructible_v<CriticalSection>);
        static_assert(!std::is_move_assignable_v<CriticalSection>);
    }

} // namespace
} // namespace act::os
