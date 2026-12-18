// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_notification_freertos.cpp
 * @brief Unit tests of what only the FreeRTOS port of Notification promises: use before the
 *        scheduler starts and in an interrupt, tasks of different priorities, and the other
 *        notifications of the task left alone.
 */

#include "act_os/notification.hpp"

#include "early_mutexes.hpp"
#include "fake_interrupt.hpp"
#include "kernel_trace.hpp"
#include "test_threads.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <atomic>
#include <cstdint>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    constexpr UBaseType_t OWN_PRIORITY = 2;
    constexpr UBaseType_t URGENT_PRIORITY = 4;

    TEST(NotificationFreertosTest, UsedBeforeTheSchedulerStarts)
    {
        EARLY_NOTIFICATION.wait();
        SUCCEED();
    }

    TEST(NotificationFreertosTest, FromAnInterrupt)
    {
        Notification notification;
        std::atomic<bool> isBack = false;
        bool isWaiting = false;
        bool isInInterrupt = true;

        {
            const TestTask waiter(
                [&notification, &isBack, &isInInterrupt]() {
                    notification.wait();
                    isInInterrupt = xPortIsInsideInterrupt() != pdFALSE;
                    isBack = true;
                },
                URGENT_PRIORITY);
            isWaiting = !isBack;
            RunAsInterrupt([&notification]() { notification.notify(); });
            // The interrupt asks for the switch: the urgent task has run already
            EXPECT_TRUE(isBack);
        }

        EXPECT_TRUE(isWaiting);
        EXPECT_FALSE(isInInterrupt);
    }

    TEST(NotificationFreertosTest, NoneIsLostWhenTheWaiterIsMoreUrgent)
    {
        constexpr int roundTripsNb = 20000;
        Notification ping;
        Notification pong;
        int answersNb = 0;
        ASSERT_EQ(uxTaskPriorityGet(nullptr), OWN_PRIORITY);

        {
            const TestTask urgent(
                [&ping, &pong, &answersNb]() {
                    for (int count = 0; count < roundTripsNb; ++count)
                    {
                        ping.wait();
                        ++answersNb;
                        pong.notify();
                    }
                },
                URGENT_PRIORITY);
            for (int count = 0; count < roundTripsNb; ++count)
            {
                ping.notify();
                pong.wait();
            }
        }

        EXPECT_EQ(answersNb, roundTripsNb);
    }

    TEST(NotificationFreertosTest, NothingRunsBeforeTheWaiterIsWoken)
    {
        // If another task ran, it could notify too: the waiter would be back, and could be deleted,
        // before the first wake
        constexpr UBaseType_t otherPriority = 3;
        Notification notification;
        std::atomic<bool> isBack = false;
        bool isBackFirst = false;

        {
            const TestTask waiter(
                [&notification, &isBack]() {
                    notification.wait();
                    isBack = true;
                },
                URGENT_PRIORITY);
            const TestTask other(
                [&isBack, &isBackFirst]() {
                    while (!WAKE_PAUSE.isReached)
                    {
                        vTaskDelay(1);
                    }
                    isBackFirst = isBack;
                },
                otherPriority);
            WAKE_PAUSE.isArmed = true;
            notification.notify();
        }

        EXPECT_TRUE(isBackFirst);
    }

    TEST(NotificationFreertosTest, LeavesTheOthersAlone)
    {
        Notification notification;
        std::atomic<bool> isNotified = false;
        xTaskNotifyGive(xTaskGetCurrentTaskHandle());

        {
            const TestThread notifier([&notification, &isNotified]() {
                SleepMs(2);
                isNotified = true;
                notification.notify();
            });
            notification.wait();
            EXPECT_TRUE(isNotified);
        }

        const std::uint32_t leftNb = ulTaskNotifyTake(pdTRUE, 0);
        EXPECT_EQ(leftNb, 1);
    }

} // namespace
} // namespace act::os
