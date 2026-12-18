// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_recursive_mutex_freertos.cpp
 * @brief Unit tests of what only the FreeRTOS port of RecursiveMutex promises: use before the
 *        scheduler starts, life of the kernel mutex, and priority inheritance.
 */

#include "act_os/recursive_mutex.hpp"

#include "early_mutexes.hpp"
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

    /** @brief Increment which loses a count each time the mutex lets two tasks in */
    void IncrementLockedTwice(RecursiveMutex &mutex, int &counter)
    {
        const std::scoped_lock lock(mutex);
        const std::scoped_lock again(mutex);
        const int value = counter;
        taskYIELD();
        counter = value + 1;
    }

    TEST(RecursiveMutexFreertosTest, LockedBeforeTheSchedulerStarts)
    {
        constexpr int tasksNb = 4;
        constexpr int incrementsNb = 1000;
        int counter = 0;

        RunInThreads(tasksNb, [&counter]() {
            for (int count = 0; count < incrementsNb; ++count)
            {
                IncrementLockedTwice(EARLY_RECURSIVE_MUTEX, counter);
            }
        });

        EXPECT_EQ(counter, 4000);
    }

    TEST(RecursiveMutexFreertosTest, FirstUseByTwoTasksTogether)
    {
        struct Counter
        {
            RecursiveMutex mutex;
            int value = 0;
        };
        std::array<Counter, 1000> counters;

        RunInThreads(2, [&counters]() {
            for (auto &counter : counters)
            {
                IncrementLockedTwice(counter.mutex, counter.value);
            }
        });

        for (const auto &counter : counters)
        {
            EXPECT_EQ(counter.value, 2);
        }
    }

    TEST(RecursiveMutexFreertosTest, DeletedOnlyIfCreated)
    {
        const int alreadyDeletedNb = deletedMutexesNb;

        {
            const RecursiveMutex neverLocked;
        }
        EXPECT_EQ(deletedMutexesNb, alreadyDeletedNb);

        {
            RecursiveMutex mutex;
            const std::scoped_lock lock(mutex);
        }
        EXPECT_EQ(deletedMutexesNb, alreadyDeletedNb + 1);
    }

    TEST(RecursiveMutexFreertosTest, RaisesTheHolder)
    {
        constexpr UBaseType_t ownPriority = 2;
        constexpr UBaseType_t waiterPriority = 4;
        RecursiveMutex mutex;
        ASSERT_EQ(uxTaskPriorityGet(nullptr), ownPriority);

        mutex.lock();
        mutex.lock();
        const TestTask waiter([&mutex]() { const std::scoped_lock lock(mutex); }, waiterPriority);
        EXPECT_EQ(uxTaskPriorityGet(nullptr), waiterPriority);

        mutex.unlock();
        EXPECT_EQ(uxTaskPriorityGet(nullptr), waiterPriority);

        mutex.unlock();
        EXPECT_EQ(uxTaskPriorityGet(nullptr), ownPriority);
    }

} // namespace
} // namespace act::os
