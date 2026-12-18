// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_thread.cpp
 * @brief Unit tests of Thread that every port must pass: where its body runs, the wait for its end,
 *        and its memory, free afterwards.
 */

#include "act_os/thread.hpp"

#include "test_threads.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    TEST(ThreadTest, RunsItsBodyInAnotherThread)
    {
        struct State
        {
            Thread thread;
            bool isCurrentInside = false;
            bool isStartedInside = false;
        } state;
        EXPECT_FALSE(state.thread.isStarted());

        state.thread.start(TestConfig(), [&state]() {
            state.isCurrentInside = state.thread.isCurrent();
            state.isStartedInside = state.thread.isStarted();
        });
        EXPECT_TRUE(state.thread.isStarted());
        EXPECT_FALSE(state.thread.isCurrent());
        state.thread.join();

        EXPECT_FALSE(state.thread.isStarted());
        EXPECT_TRUE(state.isCurrentInside);
        EXPECT_TRUE(state.isStartedInside);
    }

    TEST(ThreadTest, JoinWaitsForTheEnd)
    {
        constexpr int bodyMs = 20;
        Thread thread;
        std::atomic<bool> isDone = false;

        thread.start(TestConfig(), [&isDone]() {
            SleepMs(bodyMs);
            isDone = true;
        });
        EXPECT_FALSE(isDone);
        thread.join();

        EXPECT_TRUE(isDone);
    }

    TEST(ThreadTest, StartsAgainAfterJoin)
    {
        constexpr int timesNb = 100;
        Thread thread;
        int firstNb = 0;
        int secondNb = 0;

        for (int count = 0; count < timesNb; ++count)
        {
            thread.start(TestConfig(), [&firstNb]() { ++firstNb; });
            thread.join();
            thread.start(TestConfig(), [&secondNb]() { ++secondNb; });
            thread.join();
        }

        EXPECT_EQ(firstNb, timesNb);
        EXPECT_EQ(secondNb, timesNb);
    }

    TEST(ThreadTest, DestructorJoins)
    {
        constexpr int bodyMs = 20;
        std::atomic<bool> isDone = false;

        {
            Thread thread;
            thread.start(TestConfig(), [&isDone]() {
                SleepMs(bodyMs);
                isDone = true;
            });
        }

        EXPECT_TRUE(isDone);
    }

    TEST(ThreadTest, MemoryIsFreeAfterJoin)
    {
        constexpr int timesNb = 200;
        constexpr std::byte filler{0xA5};
        alignas(Thread) std::array<std::byte, sizeof(Thread)> storage{};
        std::atomic<int> runsNb = 0;

        for (int count = 0; count < timesNb; ++count)
        {
            auto *thread = ::new (static_cast<void *>(storage.data())) Thread;
            thread->start(TestConfig(), [&runsNb]() { ++runsNb; });
            thread->join();
            std::destroy_at(thread);
            std::ranges::fill(storage, filler);
        }
        // What would still use this memory has the time to do it
        SleepMs(2);

        EXPECT_EQ(runsNb, timesNb);
        EXPECT_EQ(std::ranges::count(storage, filler), std::ssize(storage));
    }

    TEST(ThreadTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<Thread>);
        static_assert(!std::is_copy_assignable_v<Thread>);
        static_assert(!std::is_move_constructible_v<Thread>);
        static_assert(!std::is_move_assignable_v<Thread>);
    }

} // namespace
} // namespace act::os
