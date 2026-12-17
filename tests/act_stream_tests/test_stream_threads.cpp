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
#include <optional>
#include <stdexcept>
#include <utility>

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

        {
            const os::TestThread emitter([&stream] { stream.emit(1); });
            ASSERT_TRUE(WaitFor(gate.entered));

            const os::TestThread subscriber([&] {
                // Built in place: a move would wait too
                const StreamSubscription<int> late = stream.subscribe([](const int &) {});
                doneWhenSubscribed.store(gate.done.load());
            });
            os::SleepMs(HOLD_MS);
            gate.release.store(true);
        }

        EXPECT_TRUE(doneWhenSubscribed.load());
    }

    TEST(StreamThreadsTest, MoveFromAnotherThreadWaitsForTheDelivery)
    {
        Stream<int> stream;
        Gate gate;
        int callsNb = 0;
        auto subscription = stream.subscribe([&callsNb](const int &) { ++callsNb; });
        auto blocking = stream.subscribe([&gate](const int &) {
            gate.entered.store(true);
            WaitFor(gate.release);
            gate.done.store(true);
        });
        std::atomic<bool> doneWhenMoved{false};
        std::optional<StreamSubscription<int>> moved;

        {
            const os::TestThread emitter([&stream] { stream.emit(1); });
            ASSERT_TRUE(WaitFor(gate.entered));

            const os::TestThread mover([&] {
                moved.emplace(std::move(subscription));
                doneWhenMoved.store(gate.done.load());
            });
            os::SleepMs(HOLD_MS);
            gate.release.store(true);
        }
        EXPECT_TRUE(doneWhenMoved.load());

        // The callback goes on through the new subscription
        blocking.cancel();
        stream.emit(2);
        EXPECT_EQ(callsNb, 2);
        moved.reset();
        stream.emit(3);
        EXPECT_EQ(callsNb, 2);
    }

    /** @brief A callback that emits again, and whose innermost call cancels its subscription */
    struct NestedSelfCancel
    {
        Stream<int> stream;

        /** @brief The subscription of the callback */
        std::optional<StreamSubscription<int>> own;

        /** @brief The emissions nested in the first one */
        int nestedNb;

        /** @brief Whether the innermost call throws, up to the outermost one */
        bool isThrowing;

        /** @brief The outermost call has nothing nested in it any more */
        std::atomic<bool> unnested{false};

        /** @brief The outermost call is about to return */
        std::atomic<bool> done{false};

        /** @brief The callback, called with the number of emissions its own is nested in */
        void onLevel(int level)
        {
            if (level == nestedNb)
            {
                // NOLINTNEXTLINE(bugprone-unchecked-optional-access): filled before the emission
                own.value().cancel();
                if (isThrowing)
                {
                    throw std::runtime_error("the innermost call throws");
                }
                return;
            }
            if (level > 0)
            {
                stream.emit(level + 1);
                return;
            }

            try
            {
                stream.emit(level + 1);
            }
            catch (const std::runtime_error &)
            {
                EXPECT_TRUE(isThrowing);
            }
            unnested.store(true);
            os::SleepMs(HOLD_MS);
            done.store(true);
        }
    };

    /**
     * @brief End a subscription from another thread, while the outermost call of its callback still
     *        runs after an inner one cancelled it
     * @param end Cancels or destroys the subscription
     * @return Whether the outermost call was done when end returned
     */
    bool WaitsAfterNestedSelfCancel(int nestedNb,
                                    bool isThrowing,
                                    void (*end)(std::optional<StreamSubscription<int>> &))
    {
        NestedSelfCancel nested{.nestedNb = nestedNb, .isThrowing = isThrowing};
        nested.own =
            nested.stream.subscribe([&nested](const int &level) { nested.onLevel(level); });
        std::atomic<bool> doneWhenEnded{false};

        {
            const os::TestThread other([&] {
                WaitFor(nested.unnested);
                end(nested.own);
                doneWhenEnded.store(nested.done.load());
            });
            nested.stream.emit(0);
        }

        return doneWhenEnded.load();
    }

    TEST(StreamThreadsTest, CancelAfterANestedSelfCancelWaits)
    {
        const auto cancel = [](std::optional<StreamSubscription<int>> &own) {
            own.value().cancel();
        };

        EXPECT_TRUE(WaitsAfterNestedSelfCancel(1, false, cancel));
        EXPECT_TRUE(WaitsAfterNestedSelfCancel(3, false, cancel));
        EXPECT_TRUE(WaitsAfterNestedSelfCancel(1, true, cancel));
        EXPECT_TRUE(WaitsAfterNestedSelfCancel(3, true, cancel));
    }

    TEST(StreamThreadsTest, DestructionAfterANestedSelfCancelWaits)
    {
        const auto destroy = [](std::optional<StreamSubscription<int>> &own) { own.reset(); };

        EXPECT_TRUE(WaitsAfterNestedSelfCancel(1, false, destroy));
        EXPECT_TRUE(WaitsAfterNestedSelfCancel(3, false, destroy));
        EXPECT_TRUE(WaitsAfterNestedSelfCancel(1, true, destroy));
        EXPECT_TRUE(WaitsAfterNestedSelfCancel(3, true, destroy));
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

        // The list is whole, and holds none of their subscriptions
        const long churnCalls = calls.load();
        int lastCallsNb = 0;
        const auto last = stream.subscribe([&lastCallsNb](const int &) { ++lastCallsNb; });
        stream.emit(1);
        EXPECT_EQ(lastCallsNb, 1);
        EXPECT_EQ(calls.load(), churnCalls);
    }

} // namespace
} // namespace act::stream
