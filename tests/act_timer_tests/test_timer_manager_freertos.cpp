// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_timer_manager_freertos.cpp
 * @brief Unit tests of TimerManager under FreeRTOS only: timers and a manager started before the
 *        scheduler, and the priority of the thread of the manager.
 */

#include "act_os/clock.hpp"
#include "act_os/notification.hpp"
#include "act_os/thread.hpp"
#include "act_timer/abs_timer_manager.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "before_scheduler.hpp"
#include "test_threads.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <atomic>
#include <cstddef>

#include <gtest/gtest.h>

namespace act::timer
{
namespace
{

    using namespace std::chrono_literals;

    /** @brief The priority of the manager, above the one of the tests */
    constexpr UBaseType_t URGENT_PRIORITY = 4;

    /** @brief The delay of the timer started before the scheduler */
    constexpr os::Clock::duration EARLY_DELAY = 10ms;

    /** @brief A timer and a manager, both started before the scheduler */
    struct Early
    {
        Early()
            : timer(manager, [this](Timer::StartId /*start*/) {
                  calledAt = os::Clock::now();
                  called.notify();
              })
        {
        }

        TimerManager manager;
        os::Clock::time_point calledAt;
        os::Notification called;
        Timer timer;
    };

    // Never destroyed: there is no scheduler after main
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory,cppcoreguidelines-avoid-non-const-global-variables)
    Early &EARLY = *new Early;

    TEST(TimerManagerFreertosTest, StartedBeforeTheScheduler)
    {
        ASSERT_TRUE(EARLY.called.waitUntil(os::Clock::now() + 5s));

        // The clock starts with the scheduler
        EXPECT_GE(EARLY.calledAt, os::Clock::time_point(EARLY_DELAY));
    }

    /** @brief The time of the overflow of the tick count, which the tests start close to */
    constexpr os::Clock::duration OVERFLOW_TIME =
        static_cast<os::Clock::rep>(TickType_t{0} - configINITIAL_TICK_COUNT) *
        os::Clock::PRECISION;

    /** @brief Timers whose deadlines are on both sides of the overflow of the ticks */
    class AcrossTheOverflow
    {
      public:
        static constexpr int TIMERS_NB = 4;

        explicit AcrossTheOverflow(AbsTimerManager &manager)
            : m_probes{Probe(*this, manager, 0, 150ms),
                       Probe(*this, manager, 1, 100ms),
                       Probe(*this, manager, 2, 50ms),
                       Probe(*this, manager, 3, 120ms)}
        {
        }

        /** @brief Start each timer, after the time of its start is read */
        void start()
        {
            for (Probe &probe : m_probes)
            {
                probe.startedAt = os::Clock::now();
                probe.timer.startOnce(probe.delay);
            }
        }

        // NOLINTBEGIN(misc-non-private-member-variables-in-classes): read by the test
        os::Notification allCalled;
        std::array<int, TIMERS_NB> order{};
        std::atomic<int> callsNb = 0;
        std::atomic<int> earlyNb = 0;
        // NOLINTEND(misc-non-private-member-variables-in-classes)

      private:
        struct Probe
        {
            Probe(AcrossTheOverflow &owner,
                  AbsTimerManager &manager,
                  int of,
                  os::Clock::duration in)
                : test(owner),
                  id(of),
                  delay(in),
                  timer(manager, [this](Timer::StartId /*start*/) { test.onCall(*this); })
            {
            }

            AcrossTheOverflow &test;
            int id;
            os::Clock::duration delay;
            os::Clock::time_point startedAt;
            Timer timer;
        };

        void onCall(const Probe &probe)
        {
            if (os::Clock::now() - probe.startedAt < probe.delay)
            {
                ++earlyNb;
            }
            const int rank = callsNb++;
            order.at(static_cast<std::size_t>(rank)) = probe.id;
            if (rank + 1 == TIMERS_NB)
            {
                allCalled.notify();
            }
        }

        std::array<Probe, TIMERS_NB> m_probes;
    };

    TEST(TimerManagerFreertosTest, PassesTheOverflowOfTheTicks)
    {
        constexpr os::Clock::time_point startAt(OVERFLOW_TIME - 80ms);
        if (os::Clock::now() >= startAt)
        {
            GTEST_SKIP() << "an earlier test of this process passed the overflow";
        }
        TimerManager manager;
        manager.start(os::TestConfig());
        AcrossTheOverflow timers(manager);
        while (os::Clock::now() < startAt)
        {
            os::SleepMs(1);
        }

        // One due before the overflow, the others after it
        timers.start();

        ASSERT_TRUE(timers.allCalled.waitUntil(os::Clock::now() + 5s));
        EXPECT_EQ(timers.earlyNb, 0);
        EXPECT_EQ(timers.order, (std::array{2, 1, 3, 0}));
    }

    TEST(TimerManagerFreertosTest, HasItsPriority)
    {
        /** @brief What the callback sees */
        struct Seen
        {
            os::Clock::time_point startedAt;
            os::Clock::duration late{};
            UBaseType_t priority = 0;
            std::atomic<bool> isCalled = false;
        } seen;
        TimerManager manager;
        os::ThreadConfig config = os::TestConfig();
        config.priority = URGENT_PRIORITY;
        manager.start(config);
        Timer timer(manager, [&seen](Timer::StartId /*start*/) {
            seen.late = os::Clock::now() - seen.startedAt - 10ms;
            seen.priority = uxTaskPriorityGet(nullptr);
            seen.isCalled = true;
        });

        // A task of the priority of the tests keeps the processor, without a pause, until its end
        {
            const os::TestThread spinner([&seen, &timer]() {
                seen.startedAt = os::Clock::now();
                timer.startOnce(10ms);
                const os::Clock::time_point end = seen.startedAt + 50ms;
                while (os::Clock::now() < end)
                {
                }
            });
        }

        ASSERT_TRUE(seen.isCalled);
        EXPECT_EQ(seen.priority, URGENT_PRIORITY);
        // A tick of precision, and a tick of the scheduler
        EXPECT_LE(seen.late, 2 * os::Clock::PRECISION);
    }

} // namespace
} // namespace act::timer

void act::os::UseBeforeTheScheduler()
{
    timer::Early &early = timer::EARLY;
    early.timer.startOnce(timer::EARLY_DELAY);
    early.manager.start(TestConfig(EARLY_STACK));
}
