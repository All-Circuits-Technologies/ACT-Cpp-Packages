// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_mutex_linux.cpp
 * @brief The mistakes the Linux port of Mutex and RecursiveMutex detects, in the builds that keep
 * assert()
 */

#include "act_os/mutex.hpp"
#include "act_os/recursive_mutex.hpp"

#include "test_threads.hpp"

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

#ifndef NDEBUG

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH

    TEST(MutexDeathTest, TakenTwiceBySameThreadAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                Mutex mutex;
                mutex.lock();
                mutex.lock();
            },
            "not taken twice");
    }

    TEST(MutexDeathTest, TryLockBySameThreadAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                Mutex mutex;
                mutex.lock();
                static_cast<void>(mutex.try_lock());
            },
            "not taken twice");
    }

    TEST(MutexDeathTest, GivenBackWithoutHoldingAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                Mutex mutex;
                mutex.unlock();
            },
            "the thread that holds it");
    }

    TEST(MutexDeathTest, GivenBackByAnotherThreadAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                Mutex mutex;
                RunInThreads(1, [&mutex]() { mutex.lock(); });
                mutex.unlock();
            },
            "the thread that holds it");
    }

    TEST(RecursiveMutexDeathTest, GivenBackMoreTimesThanTakenAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                RecursiveMutex mutex;
                mutex.lock();
                mutex.lock();
                mutex.unlock();
                mutex.unlock();
                mutex.unlock();
            },
            "the thread that holds it");
    }

    TEST(RecursiveMutexDeathTest, GivenBackByAnotherThreadAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                RecursiveMutex mutex;
                RunInThreads(1, [&mutex]() { mutex.lock(); });
                mutex.unlock();
            },
            "the thread that holds it");
    }

    // NOLINTEND(readability-function-cognitive-complexity)

#endif

} // namespace
} // namespace act::os
