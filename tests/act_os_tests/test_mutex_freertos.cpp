// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_mutex_freertos.cpp
 * @brief Unit tests of what only the FreeRTOS port of Mutex promises: use before the scheduler
 *        starts, life of the kernel mutex, and priority inheritance.
 */

#include "act_os/mutex.hpp"

#include "before_scheduler.hpp"
#include "test_threads.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <mutex>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): used by main, then by a test
    constinit Mutex EARLY_MUTEX;
    constinit bool IS_EARLY_TRY_LOCK_OK = false;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    /** @brief Increment which loses a count each time the mutex lets two tasks in */
    void IncrementLocked(Mutex &mutex, int &counter)
    {
        const std::scoped_lock lock(mutex);
        const int value = counter;
        taskYIELD();
        counter = value + 1;
    }

    TEST(MutexFreertosTest, LockedBeforeTheSchedulerStarts)
    {
        constexpr int tasksNb = 4;
        constexpr int incrementsNb = 1000;
        int counter = 0;

        RunInThreads(tasksNb, [&counter]() {
            for (int count = 0; count < incrementsNb; ++count)
            {
                IncrementLocked(EARLY_MUTEX, counter);
            }
        });

        EXPECT_TRUE(IS_EARLY_TRY_LOCK_OK);
        EXPECT_EQ(counter, 4000);
    }

    TEST(MutexFreertosTest, FirstUseByTwoTasksTogether)
    {
        struct Counter
        {
            Mutex mutex;
            int value = 0;
        };
        std::array<Counter, 1000> counters;

        RunInThreads(2, [&counters]() {
            for (auto &counter : counters)
            {
                IncrementLocked(counter.mutex, counter.value);
            }
        });

        for (const auto &counter : counters)
        {
            EXPECT_EQ(counter.value, 2);
        }
    }

    TEST(MutexFreertosTest, DeletedOnlyIfCreated)
    {
        const int alreadyDeletedNb = deletedMutexesNb;

        {
            const Mutex neverLocked;
        }
        EXPECT_EQ(deletedMutexesNb, alreadyDeletedNb);

        {
            Mutex mutex;
            const std::scoped_lock lock(mutex);
        }
        EXPECT_EQ(deletedMutexesNb, alreadyDeletedNb + 1);
    }

    TEST(MutexFreertosTest, RaisesTheHolder)
    {
        constexpr UBaseType_t ownPriority = 2;
        constexpr UBaseType_t waiterPriority = 4;
        Mutex mutex;
        ASSERT_EQ(uxTaskPriorityGet(nullptr), ownPriority);

        mutex.lock();
        const TestTask waiter([&mutex]() { const std::scoped_lock lock(mutex); }, waiterPriority);
        EXPECT_EQ(uxTaskPriorityGet(nullptr), waiterPriority);

        mutex.unlock();
        EXPECT_EQ(uxTaskPriorityGet(nullptr), ownPriority);
    }

} // namespace

void UseMutexBeforeTheScheduler()
{
    EARLY_MUTEX.lock();
    EARLY_MUTEX.unlock();
    IS_EARLY_TRY_LOCK_OK = EARLY_MUTEX.try_lock();
    EARLY_MUTEX.unlock();
}

} // namespace act::os
