// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_stream_threads.cpp
 * @brief The event stream between threads: what waits for a delivery, and deliveries that never
 *        overlap.
 */

#include "act_stream/stream.hpp"
#include "act_stream/stream_subscription.hpp"

#include "test_threads.hpp"
#include "wait_for.hpp"

#include <atomic>
#include <chrono>
#include <deque>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    /** @brief How long the test holds a callback before it lets it return */
    constexpr int HOLD_MS = 20;

    /** @brief How long a callback in flight lasts */
    constexpr int IN_FLIGHT_MS = 5;

    /** @brief How often a test looks at the time */
    constexpr int POLL_MS = 10;

    /** @brief The flags a blocking callback and the test share */
    struct Gate
    {
        /** @brief The callback runs */
        std::atomic<bool> entered{false};

        /** @brief The callback may return */
        std::atomic<bool> release{false};

        /** @brief The callback is about to return */
        std::atomic<bool> done{false};

        /** @brief The callback's own subscription, if it uses it */
        StreamSubscription<int> *own{};
    };

    TEST(StreamThreadsTest, CancelFromAnotherThreadWaitsForTheWholeDelivery)
    {
        Stream<int> stream;
        Gate gate;
        auto a = stream.subscribe([](const int &) {});
        const auto b = stream.subscribe([&gate](const int &) {
            gate.entered.store(true);
            WaitFor(gate.release);
            gate.done.store(true);
        });
        std::atomic<bool> doneWhenCancelled{false};

        {
            const os::TestThread emitter([&stream] { stream.emit(1); });
            ASSERT_TRUE(WaitFor(gate.entered));

            // a was called already; its cancel() waits for b all the same.
            const os::TestThread canceller([&] {
                a.cancel();
                doneWhenCancelled.store(gate.done.load());
            });
            os::SleepMs(HOLD_MS);
            gate.release.store(true);
        }

        EXPECT_TRUE(doneWhenCancelled.load());
    }

    TEST(StreamThreadsTest, OwnerCancelRacingTheCallbacksOwnCancelWaits)
    {
        Stream<int> stream;
        Gate gate;
        StreamSubscription<int> subscription = stream.subscribe([&gate](const int &) {
            gate.own->cancel();
            gate.entered.store(true);
            WaitFor(gate.release);
            gate.done.store(true);
        });
        gate.own = &subscription;
        std::atomic<bool> doneWhenCancelled{false};

        {
            const os::TestThread emitter([&stream] { stream.emit(1); });
            const os::TestThread owner([&] {
                WaitFor(gate.entered);
                subscription.cancel();
                doneWhenCancelled.store(gate.done.load());
            });
            ASSERT_TRUE(WaitFor(gate.entered));
            os::SleepMs(HOLD_MS);
            gate.release.store(true);
        }

        EXPECT_TRUE(doneWhenCancelled.load());
    }

    TEST(StreamThreadsTest, SubscribeFromAnotherThreadWaitsForTheDelivery)
    {
        Stream<int> stream;
        Gate gate;
        const auto blocking = stream.subscribe([&gate](const int &) {
            gate.entered.store(true);
            WaitFor(gate.release);
            gate.done.store(true);
        });
        std::atomic<bool> doneWhenSubscribed{false};
        StreamSubscription<int> late;

        {
            const os::TestThread emitter([&stream] { stream.emit(1); });
            ASSERT_TRUE(WaitFor(gate.entered));

            const os::TestThread subscriber([&] {
                late = stream.subscribe([](const int &) {});
                doneWhenSubscribed.store(gate.done.load());
            });
            os::SleepMs(HOLD_MS);
            gate.release.store(true);
        }

        EXPECT_TRUE(doneWhenSubscribed.load());
    }

    /** @brief What the callback of concurrent emissions counts */
    struct Overlap
    {
        /** @brief The callbacks running now */
        std::atomic<int> inside{0};

        /** @brief Whether two ever ran at once */
        std::atomic<bool> seen{false};

        /** @brief The calls */
        std::atomic<long> calls{0};
    };

    TEST(StreamThreadsTest, ConcurrentEmitsDoNotOverlap)
    {
        constexpr int EMITTERS = 4;
        constexpr int EMITS = 1000;
        Stream<int> stream;
        Overlap overlap;
        const auto subscription = stream.subscribe([&overlap](const int &) {
            if (overlap.inside.fetch_add(1) + 1 > 1)
            {
                overlap.seen.store(true);
            }
            overlap.calls.fetch_add(1);
            overlap.inside.fetch_sub(1);
        });

        os::RunInThreads(EMITTERS, [&stream] {
            for (int j = 0; j < EMITS; ++j)
            {
                stream.emit(j);
            }
        });

        EXPECT_FALSE(overlap.seen.load());
        EXPECT_EQ(overlap.calls.load(), EMITTERS * EMITS);
    }

    // One thread emits while another subscribes: the list stays whole.
    TEST(StreamThreadsTest, ConcurrentSubscribeAndEmit)
    {
        constexpr int ITERATIONS = 200;
        for (int iteration = 0; iteration < ITERATIONS; ++iteration)
        {
            Stream<int> stream;
            std::atomic<int> calls{0};
            StreamSubscription<int> subscription;

            {
                const os::TestThread emitter([&stream] { stream.emit(1); });
                const os::TestThread subscriber([&] {
                    subscription = stream.subscribe([&calls](const int &) { calls.fetch_add(1); });
                });
            }

            // The first emit may have missed it; the second reaches it once.
            const int before = calls.load();
            stream.emit(2);
            EXPECT_EQ(calls.load(), before + 1);
        }
    }

    TEST(StreamThreadsTest, CancelWaitsForTheCallbackInFlight)
    {
        constexpr int ITERATIONS = 5;
        for (int iteration = 0; iteration < ITERATIONS; ++iteration)
        {
            Stream<int> stream;
            Gate gate;
            StreamSubscription<int> subscription = stream.subscribe([&gate](const int &) {
                gate.entered.store(true);
                os::SleepMs(IN_FLIGHT_MS);
                gate.done.store(true);
            });

            const os::TestThread emitter([&stream] { stream.emit(1); });
            ASSERT_TRUE(WaitFor(gate.entered));
            subscription.cancel();
            EXPECT_TRUE(gate.done.load());
        }
    }

    TEST(StreamThreadsTest, ConcurrentChurnForAFixedTime)
    {
        constexpr int THREADS = 4;
        constexpr auto DURATION = std::chrono::milliseconds(200);
        Stream<int> stream;
        std::atomic<bool> stop{false};
        std::atomic<long> calls{0};

        std::deque<os::TestThread> threads;
        for (int i = 0; i < THREADS; ++i)
        {
            threads.emplace_back([&] {
                while (!stop.load())
                {
                    stream.emit(1);
                }
            });
            threads.emplace_back([&] {
                while (!stop.load())
                {
                    auto subscription =
                        stream.subscribe([&calls](const int &) { calls.fetch_add(1); });
                    os::SleepMs(0);
                    subscription.cancel();
                }
            });
        }

        const auto end = std::chrono::steady_clock::now() + DURATION;
        while (std::chrono::steady_clock::now() < end)
        {
            os::SleepMs(POLL_MS);
        }
        stop.store(true);
        threads.clear();
        SUCCEED();
    }

} // namespace
} // namespace act::stream
