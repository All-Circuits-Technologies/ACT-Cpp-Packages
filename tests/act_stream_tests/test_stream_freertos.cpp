// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_stream_freertos.cpp
 * @brief The streams under FreeRTOS only: use before the scheduler starts, and tasks of different
 *        priorities.
 */

#include "act_stream/stream.hpp"
#include "act_stream/stream_subscription.hpp"

#include "before_scheduler.hpp"
#include "test_threads.hpp"
#include "wait_for.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <atomic>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): used by main, then by a test
    Stream<int> EARLY_STREAM;
    StreamSubscription<int> EARLY_SUBSCRIPTION;
    int EARLY_CALLS_NB = 0;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    TEST(StreamFreertosTest, UsedBeforeTheSchedulerStarts)
    {
        EXPECT_EQ(EARLY_CALLS_NB, 1);

        EARLY_STREAM.emit(2);

        EXPECT_EQ(EARLY_CALLS_NB, 2);
    }

    TEST(StreamFreertosTest, UrgentCancelWaitsForTheDelivery)
    {
        struct Gate
        {
            std::atomic<bool> entered = false;
            std::atomic<bool> release = false;
            std::atomic<bool> done = false;
        };
        constexpr UBaseType_t ownPriority = 2;
        constexpr UBaseType_t urgentPriority = 4;
        Stream<int> stream;
        Gate gate;
        auto subscription = stream.subscribe([&gate](const int &) {
            gate.entered = true;
            WaitFor(gate.release);
            gate.done = true;
        });
        std::atomic<bool> isCancelled = false;
        std::atomic<bool> doneWhenCancelled = false;
        ASSERT_EQ(uxTaskPriorityGet(nullptr), ownPriority);

        {
            const os::TestTask emitter([&stream] { stream.emit(1); }, ownPriority);
            ASSERT_TRUE(WaitFor(gate.entered));

            // It runs as soon as it is created, until it waits
            const os::TestTask urgent(
                [&] {
                    subscription.cancel();
                    doneWhenCancelled = gate.done.load();
                    isCancelled = true;
                },
                urgentPriority);
            EXPECT_FALSE(isCancelled);
            gate.release = true;
        }

        EXPECT_TRUE(isCancelled);
        EXPECT_TRUE(doneWhenCancelled);
    }

} // namespace
} // namespace act::stream

void act::os::UseBeforeTheScheduler()
{
    stream::EARLY_SUBSCRIPTION =
        stream::EARLY_STREAM.subscribe([](const int &) { ++stream::EARLY_CALLS_NB; });
    stream::EARLY_STREAM.emit(1);
}
