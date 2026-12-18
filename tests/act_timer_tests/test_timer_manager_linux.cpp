// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_timer_manager_linux.cpp
 * @brief Unit tests of TimerManager on Linux only: the mistakes of its callers, which stop the
 *        program on an assertion
 */

#include "act_os/notification.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "test_threads.hpp"

#include <optional>
#include <utility>

#include <gtest/gtest.h>

namespace act::timer
{
namespace
{

#ifndef NDEBUG

    using namespace std::chrono_literals;

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH
    TEST(TimerManagerDeathTest, StartTwiceAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                TimerManager manager;
                manager.start(os::TestConfig());
                manager.start(os::TestConfig());
            },
            "a thread is joined before it starts again");
    }

    TEST(TimerManagerDeathTest, StopFromACallbackAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                TimerManager manager;
                os::Notification never;
                Timer timer(manager, [&manager](Timer::StartId /*start*/) { manager.stop(); });
                manager.start(os::TestConfig());
                timer.startOnce(1ms);
                never.wait();
            },
            "a thread does not join itself");
    }

    TEST(TimerManagerDeathTest, DestroyedInItsCallbackAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                TimerManager manager;
                os::Notification never;
                std::optional<Timer> timer;
                timer.emplace(manager, [&timer](Timer::StartId /*start*/) { timer.reset(); });
                manager.start(os::TestConfig());
                timer->startOnce(1ms);
                never.wait();
            },
            "not destroyed by its own callback");
    }

    TEST(TimerManagerDeathTest, DestroyedBeforeItsTimerAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        std::optional<TimerManager> manager(std::in_place);
        std::optional<Timer> timer(std::in_place, *manager, [](Timer::StartId /*start*/) {});
        manager->start(os::TestConfig());

        EXPECT_DEATH(manager.reset(), "destroyed after its timers");

        timer.reset();
        manager.reset();
    }
    // NOLINTEND(readability-function-cognitive-complexity)

#endif

} // namespace
} // namespace act::timer
