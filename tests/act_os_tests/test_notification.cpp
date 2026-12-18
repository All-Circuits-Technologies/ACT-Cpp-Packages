// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_notification.cpp
 * @brief Unit tests of Notification that every port must pass: the wait, with a deadline too, what
 * is notified before it, and no notification lost between two threads.
 */

#include "act_os/clock.hpp"
#include "act_os/notification.hpp"

#include "test_threads.hpp"

#include <atomic>
#include <chrono>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    /** @brief Long enough for a thread that does not wait to go on */
    constexpr int WAIT_MS = 20;

    TEST(NotificationTest, WakesTheThreadThatWaits)
    {
        Notification notification;
        std::atomic<bool> isBack = false;

        {
            const TestThread waiter([&notification, &isBack]() {
                notification.wait();
                isBack = true;
            });
            SleepMs(WAIT_MS);
            EXPECT_FALSE(isBack);
            notification.notify();
        }

        EXPECT_TRUE(isBack);
    }

    TEST(NotificationTest, MadeBeforeTheWaitIsNotLost)
    {
        Notification notification;

        notification.notify();
        notification.wait();

        SUCCEED();
    }

    TEST(NotificationTest, SeveralCountAsOne)
    {
        Notification notification;
        std::atomic<int> waitsNb = 0;
        notification.notify();
        notification.notify();
        notification.notify();

        {
            const TestThread waiter([&notification, &waitsNb]() {
                notification.wait();
                ++waitsNb;
                notification.wait();
                ++waitsNb;
            });
            SleepMs(WAIT_MS);
            EXPECT_EQ(waitsNb, 1);
            notification.notify();
        }

        EXPECT_EQ(waitsNb, 2);
    }

    TEST(NotificationTest, AnotherThreadCanWaitNext)
    {
        Notification notification;
        std::atomic<int> waitsNb = 0;

        {
            const auto waitOnce = [&notification, &waitsNb]() {
                notification.wait();
                ++waitsNb;
            };
            const TestThread first(waitOnce);
            SleepMs(WAIT_MS);
            notification.notify();
            SleepMs(WAIT_MS);
            // The first one still exists, so it is not taken for the second
            const TestThread second(waitOnce);
            SleepMs(WAIT_MS);
            notification.notify();
        }

        EXPECT_EQ(waitsNb, 2);
    }

    TEST(NotificationTest, NoneIsLostBetweenTwoThreads)
    {
        constexpr int roundTripsNb = 20000;
        Notification ping;
        Notification pong;
        int answersNb = 0;

        {
            const TestThread other([&ping, &pong, &answersNb]() {
                for (int count = 0; count < roundTripsNb; ++count)
                {
                    ping.wait();
                    ++answersNb;
                    pong.notify();
                }
            });
            for (int count = 0; count < roundTripsNb; ++count)
            {
                ping.notify();
                pong.wait();
            }
        }

        EXPECT_EQ(answersNb, roundTripsNb);
    }

    TEST(NotificationTest, CanBeDestroyedAsSoonAsTheWaitReturns)
    {
        constexpr int timesNb = 2000;
        std::atomic<Notification *> current = nullptr;
        std::atomic<bool> isOver = false;

        {
            const TestThread notifier([&current, &isOver]() {
                while (!isOver)
                {
                    if (Notification *notification = current.exchange(nullptr);
                        notification != nullptr)
                    {
                        notification->notify();
                    }
                    SleepMs(0);
                }
            });
            for (int count = 0; count < timesNb; ++count)
            {
                Notification notification;
                current = &notification;
                notification.wait();
            }
            isOver = true;
        }

        SUCCEED();
    }

    TEST(NotificationTest, WaitUntilReturnsWhenNotified)
    {
        constexpr std::chrono::milliseconds notifiedAfter(20);
        constexpr std::chrono::seconds deadline(1);
        constexpr std::chrono::milliseconds backBefore(500);
        Notification notification;
        bool isNotified = false;
        Clock::duration waited{};

        {
            const TestThread notifier([&notification, notifiedAfter]() {
                SleepMs(static_cast<int>(notifiedAfter.count()));
                notification.notify();
            });
            const Clock::time_point start = Clock::now();
            isNotified = notification.waitUntil(start + deadline);
            waited = Clock::now() - start;
        }

        EXPECT_TRUE(isNotified);
        EXPECT_LT(waited, backBefore);
    }

    TEST(NotificationTest, WaitUntilReturnsAtTheDeadline)
    {
        constexpr std::chrono::milliseconds delay(30);
        Notification notification;

        const Clock::time_point deadline = Clock::now() + delay;
        const bool isNotified = notification.waitUntil(deadline);

        EXPECT_FALSE(isNotified);
        EXPECT_GE(Clock::now(), deadline);
    }

    TEST(NotificationTest, WaitUntilInThePastReturnsAtOnce)
    {
        constexpr std::chrono::milliseconds late(1);
        constexpr std::chrono::milliseconds atOnce(10);
        Notification notification;

        const Clock::time_point start = Clock::now();
        const bool isNotified = notification.waitUntil(start - late);
        const Clock::duration waited = Clock::now() - start;
        notification.notify();
        const bool isNotifiedBefore = notification.waitUntil(start - late);

        EXPECT_FALSE(isNotified);
        EXPECT_LT(waited, atOnce);
        EXPECT_TRUE(isNotifiedBefore);
    }

    TEST(NotificationTest, WaitUntilThenWait)
    {
        constexpr std::chrono::milliseconds delay(5);
        Notification notification;

        // A deadline reached leaves nothing behind, and the next notification is not lost
        EXPECT_FALSE(notification.waitUntil(Clock::now() + delay));
        {
            const TestThread notifier([&notification]() {
                SleepMs(WAIT_MS);
                notification.notify();
            });
            notification.wait();
        }
        EXPECT_FALSE(notification.waitUntil(Clock::now() + delay));
    }

    TEST(NotificationTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<Notification>);
        static_assert(!std::is_copy_assignable_v<Notification>);
        static_assert(!std::is_move_constructible_v<Notification>);
        static_assert(!std::is_move_assignable_v<Notification>);
    }

} // namespace
} // namespace act::os
