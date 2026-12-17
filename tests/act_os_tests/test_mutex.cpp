// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_mutex.cpp
 * @brief Unit tests of Mutex that every port must pass: mutual exclusion between threads,
 *        try_lock, use through the locks of the standard library, and use before main.
 */

#include "act_os/mutex.hpp"

#include "test_threads.hpp"

#include <mutex>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    /** @brief Try to take the mutex from another thread: a thread must not try a mutex it holds */
    bool CanBeLockedFromAnotherThread(Mutex &mutex)
    {
        bool locked = false;
        RunInThreads(1, [&mutex, &locked]() {
            locked = mutex.try_lock();
            if (locked)
            {
                mutex.unlock();
            }
        });
        return locked;
    }

    /** @brief Locks a mutex in its constructor */
    struct LocksWhenConstructed
    {
        explicit LocksWhenConstructed(Mutex &mutex)
        {
            const std::scoped_lock lock(mutex);
        }
    };

    // constinit: ready before the constructor of any global, in any file
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): what the test is about
    constinit Mutex GLOBAL_MUTEX;
    const LocksWhenConstructed GLOBAL_USER(GLOBAL_MUTEX);

    TEST(MutexTest, CountsWithoutLossBetweenThreads)
    {
        constexpr int threadsNb = 4;
        constexpr int incrementsNb = 50000;
        Mutex mutex;
        long counter = 0;

        RunInThreads(threadsNb, [&mutex, &counter]() {
            for (int count = 0; count < incrementsNb; ++count)
            {
                const std::scoped_lock lock(mutex);
                ++counter;
            }
        });

        EXPECT_EQ(counter, 200000);
    }

    TEST(MutexTest, TryLockFailsWhileHeld)
    {
        Mutex mutex;

        mutex.lock();
        EXPECT_FALSE(CanBeLockedFromAnotherThread(mutex));

        mutex.unlock();
        EXPECT_TRUE(CanBeLockedFromAnotherThread(mutex));
    }

    TEST(MutexTest, ScopedLockGivesBackOnReturn)
    {
        Mutex mutex;
        const auto returnWhileLocked = [&mutex]() {
            const std::scoped_lock lock(mutex);
            return CanBeLockedFromAnotherThread(mutex);
        };

        EXPECT_FALSE(returnWhileLocked());
        EXPECT_TRUE(CanBeLockedFromAnotherThread(mutex));
    }

    TEST(MutexTest, UniqueLockWorks)
    {
        Mutex mutex;

        const std::unique_lock lock(mutex, std::try_to_lock);

        EXPECT_TRUE(lock.owns_lock());
        EXPECT_FALSE(CanBeLockedFromAnotherThread(mutex));
    }

    TEST(MutexTest, UsableBeforeMain)
    {
        const std::scoped_lock lock(GLOBAL_MUTEX);
        EXPECT_FALSE(CanBeLockedFromAnotherThread(GLOBAL_MUTEX));
    }

    TEST(MutexTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<Mutex>);
        static_assert(!std::is_copy_assignable_v<Mutex>);
        static_assert(!std::is_move_constructible_v<Mutex>);
        static_assert(!std::is_move_assignable_v<Mutex>);
    }

} // namespace
} // namespace act::os
