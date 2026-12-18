// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_state_stream_threads.cpp
 * @brief The state stream between threads: value() never waits for a delivery, and follows the
 *        order of the deliveries.
 */

#include "act_stream/state_stream.hpp"

#include "test_threads.hpp"
#include "wait_for.hpp"

#include <atomic>
#include <deque>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    /** @brief The threads that emit at once */
    constexpr int EMITTERS = 4;

    /** @brief The values each of them emits */
    constexpr int VALUES = 500;

    /** @brief The flags a blocking callback and the test share */
    struct Gate
    {
        /** @brief The callback runs */
        std::atomic<bool> entered{false};

        /** @brief The callback may return */
        std::atomic<bool> release{false};
    };

    TEST(StateStreamThreadsTest, ValueDoesNotWaitForADelivery)
    {
        StateStream<int> stream{0};
        Gate gate;
        const auto blocking = stream.subscribe([&gate](const int &) {
            gate.entered.store(true);
            WaitFor(gate.release);
        });
        std::atomic<bool> read{false};
        std::atomic<int> seen{0};
        bool readInTime = false;

        {
            const os::TestThread emitter([&stream] { stream.emit(1); });
            ASSERT_TRUE(WaitFor(gate.entered));

            // Read while the callback holds the delivery: a read that waited would not end before
            // release, which is set only after.
            const os::TestThread reader([&] {
                seen.store(stream.value());
                read.store(true);
            });
            readInTime = WaitFor(read);
            gate.release.store(true);
        }

        EXPECT_TRUE(readInTime);
        EXPECT_EQ(seen.load(), 1);
    }

    /** @brief What the callback of concurrent emissions compares */
    struct Comparison
    {
        StateStream<int> stream{-1};

        /** @brief The last value delivered */
        int last = -1;

        /** @brief The deliveries during which value() was another one */
        int differencesNb = 0;
    };

    TEST(StateStreamThreadsTest, ConcurrentEmitsLeaveValueOnTheLastDelivered)
    {
        Comparison comparison;
        auto &stream = comparison.stream;
        const auto compare = stream.subscribe([&comparison](const int &value) {
            comparison.last = value;
            // The other threads have the time to emit, and must wait
            os::SleepMs(0);
            if (comparison.stream.value() != value)
            {
                ++comparison.differencesNb;
            }
        });

        {
            std::deque<os::TestThread> emitters;
            for (int emitter = 0; emitter < EMITTERS; ++emitter)
            {
                emitters.emplace_back([&stream, emitter] {
                    for (int value = 0; value < VALUES; ++value)
                    {
                        stream.emit((emitter * VALUES) + value);
                    }
                });
            }
        }

        EXPECT_EQ(comparison.differencesNb, 0);
        EXPECT_NE(comparison.last, -1);
        EXPECT_EQ(stream.value(), comparison.last);
    }

} // namespace
} // namespace act::stream
