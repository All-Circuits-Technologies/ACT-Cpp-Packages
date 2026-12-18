// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_recursive_mutex.cpp
 * @brief Unit tests of RecursiveMutex that every port must pass: taken again by its holder, mutual
 *        exclusion between threads, and use before main.
 */

#include "act_os/recursive_mutex.hpp"

#include "test_threads.hpp"

#include <atomic>
#include <mutex>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    /** @brief Locks a mutex twice in its constructor */
    struct LocksTwiceWhenConstructed
    {
        explicit LocksTwiceWhenConstructed(RecursiveMutex &mutex)
        {
            const std::scoped_lock lock(mutex);
            const std::scoped_lock again(mutex);
        }
    };

    // constinit: ready before the constructor of any global, in any file
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): what the test is about
    constinit RecursiveMutex GLOBAL_MUTEX;
    const LocksTwiceWhenConstructed GLOBAL_USER(GLOBAL_MUTEX);

    TEST(RecursiveMutexTest, TakenAgainByItsHolder)
    {
        constexpr int timesNb = 3;
        RecursiveMutex mutex;
        int takenNb = 0;

        RunInThreads(1, [&mutex, &takenNb]() {
            for (int count = 0; count < timesNb; ++count)
            {
                mutex.lock();
                ++takenNb;
            }
            for (int count = 0; count < timesNb; ++count)
            {
                mutex.unlock();
            }
        });

        EXPECT_EQ(takenNb, timesNb);
    }

    TEST(RecursiveMutexTest, KeptUntilGivenBackAsManyTimes)
    {
        constexpr int waitMs = 20;
        RecursiveMutex mutex;
        std::atomic<bool> isTakenByOther = false;

        mutex.lock();
        mutex.lock();
        {
            const TestThread other([&mutex, &isTakenByOther]() {
                const std::scoped_lock lock(mutex);
                isTakenByOther = true;
            });

            mutex.unlock();
            SleepMs(waitMs);
            EXPECT_FALSE(isTakenByOther);

            mutex.unlock();
        }
        EXPECT_TRUE(isTakenByOther);
    }

    TEST(RecursiveMutexTest, CountsWithoutLossBetweenThreads)
    {
        constexpr int threadsNb = 4;
        constexpr int incrementsNb = 50000;
        RecursiveMutex mutex;
        long counter = 0;

        RunInThreads(threadsNb, [&mutex, &counter]() {
            for (int count = 0; count < incrementsNb; ++count)
            {
                const std::scoped_lock lock(mutex);
                const std::scoped_lock again(mutex);
                ++counter;
            }
        });

        EXPECT_EQ(counter, 200000);
    }

    TEST(RecursiveMutexTest, UsableBeforeMain)
    {
        bool isTaken = false;

        // Another thread: the one that ran before main could take it again if it still had it
        RunInThreads(1, [&isTaken]() {
            const std::scoped_lock lock(GLOBAL_MUTEX);
            isTaken = true;
        });

        EXPECT_TRUE(isTaken);
    }

    TEST(RecursiveMutexTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<RecursiveMutex>);
        static_assert(!std::is_copy_assignable_v<RecursiveMutex>);
        static_assert(!std::is_move_constructible_v<RecursiveMutex>);
        static_assert(!std::is_move_assignable_v<RecursiveMutex>);
    }

} // namespace
} // namespace act::os
