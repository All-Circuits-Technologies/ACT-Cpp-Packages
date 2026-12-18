// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_timer_manager.cpp
 * @brief Unit tests of TimerManager, on both ports: calls in its thread and never early, the wake
 * of its thread, its stop, the destruction of a timer during its call, and starts and stops from
 * several threads.
 *
 * The callbacks run in the thread of the manager, a task under FreeRTOS: they neither allocate nor
 * print, see TestTask.
 */

#include "act_os/clock.hpp"
#include "act_os/notification.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "test_threads.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <deque>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace act::timer
{
namespace
{

    using namespace std::chrono_literals;

    /** @brief How long a test waits for a call that must come */
    constexpr os::Clock::duration MOST_WAIT = 5s;

    /** @brief How long the thread of the test lets the one of the manager reach its wait */
    constexpr int SETTLE_MS = 10;

    /** @brief Wait for a notification, MOST_WAIT at most */
    [[nodiscard]] bool WaitFor(os::Notification &notification, os::Clock::duration most = MOST_WAIT)
    {
        return notification.waitUntil(os::Clock::now() + most);
    }

    /** @brief A timer that counts its calls, and notifies each of them */
    struct CountedTimer
    {
        explicit CountedTimer(AbsTimerManager &manager)
            : timer(manager, [this](Timer::StartId start) {
                  ++callsNb;
                  if (timer.isCurrent(start))
                  {
                      ++currentNb;
                  }
                  called.notify();
              })
        {
        }

        std::atomic<int> callsNb = 0;

        /** @brief The calls of a start that was still the last one */
        std::atomic<int> currentNb = 0;

        os::Notification called;
        Timer timer;
    };

    TEST(TimerManagerTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<TimerManager>);
        static_assert(!std::is_copy_assignable_v<TimerManager>);
        static_assert(!std::is_move_constructible_v<TimerManager>);
        static_assert(!std::is_move_assignable_v<TimerManager>);
    }

    TEST(TimerManagerTest, CallsInItsThread)
    {
        TimerManager manager;
        manager.start(os::TestConfig());
        CountedTimer counted(manager);

        counted.timer.startOnce(10ms);

        // The test waits here, while another thread calls
        EXPECT_TRUE(WaitFor(counted.called));
        EXPECT_EQ(counted.callsNb, 1);
    }

    /** @brief Timers that check each delay against the time of their start */
    class NeverEarly
    {
      public:
        static constexpr int TIMERS_NB = 50;

        explicit NeverEarly(AbsTimerManager &manager)
        {
            for (int idx = 0; idx < TIMERS_NB; ++idx)
            {
                m_probes.emplace_back(*this, manager, std::chrono::milliseconds(idx + 1));
            }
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
        std::atomic<int> callsNb = 0;
        std::atomic<int> earlyNb = 0;
        // NOLINTEND(misc-non-private-member-variables-in-classes)

      private:
        struct Probe
        {
            Probe(NeverEarly &owner, AbsTimerManager &manager, os::Clock::duration of)
                : test(owner),
                  delay(of),
                  timer(manager, [this](Timer::StartId /*start*/) { test.onCall(*this); })
            {
            }

            NeverEarly &test;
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
            if (++callsNb == TIMERS_NB)
            {
                allCalled.notify();
            }
        }

        std::deque<Probe> m_probes;
    };

    TEST(TimerManagerTest, NeverEarly)
    {
        TimerManager manager;
        manager.start(os::TestConfig());
        NeverEarly timers(manager);

        timers.start();

        EXPECT_TRUE(WaitFor(timers.allCalled));
        EXPECT_EQ(timers.callsNb, NeverEarly::TIMERS_NB);
        EXPECT_EQ(timers.earlyNb, 0);
    }

    TEST(TimerManagerTest, AnEarlierStartWakesTheThread)
    {
        TimerManager manager;
        manager.start(os::TestConfig());
        CountedTimer later(manager);
        CountedTimer sooner(manager);
        later.timer.startOnce(1s);
        // The thread sleeps until the deadline of the first one
        os::SleepMs(SETTLE_MS);

        const os::Clock::time_point start = os::Clock::now();
        sooner.timer.startOnce(20ms);

        EXPECT_TRUE(sooner.called.waitUntil(start + 500ms));
        EXPECT_EQ(later.callsNb, 0);
    }

    TEST(TimerManagerTest, StartedBeforeTheManager)
    {
        TimerManager manager;
        CountedTimer counted(manager);
        counted.timer.startOnce(10ms);

        manager.start(os::TestConfig());

        EXPECT_TRUE(WaitFor(counted.called));
    }

    TEST(TimerManagerTest, StopThenStartKeepsTheTimers)
    {
        TimerManager manager;
        manager.start(os::TestConfig());
        CountedTimer single(manager);
        CountedTimer periodic(manager);
        // Half a period of margin on each side of what follows, for a loaded machine
        single.timer.startOnce(1s);
        periodic.timer.startPeriodic(1s);

        manager.stop();
        EXPECT_TRUE(single.timer.isRunning());
        EXPECT_TRUE(periodic.timer.isRunning());
        // The deadlines of 1, 2, 3 and 4 s pass while it is stopped
        constexpr int STOPPED_MS = 4500;
        os::SleepMs(STOPPED_MS);
        EXPECT_EQ(single.callsNb, 0);
        manager.start(os::TestConfig());

        EXPECT_TRUE(WaitFor(periodic.called));
        manager.stop();
        EXPECT_EQ(single.callsNb, 1);
        EXPECT_EQ(periodic.callsNb, 1);
        // The calls of 2, 3 and 4 s are dropped
        EXPECT_EQ(periodic.timer.missedPeriods(), 3);
    }

    TEST(TimerManagerTest, StopOfAStoppedManagerDoesNothing)
    {
        TimerManager manager;
        manager.stop();
        manager.start(os::TestConfig());
        manager.stop();
        manager.stop();
    }

    /** @brief A timer whose callback takes long, then starts itself again and another timer */
    struct SlowTimer
    {
        static constexpr int CALL_MS = 50;

        explicit SlowTimer(AbsTimerManager &manager)
            : other(manager),
              timer(std::in_place, manager, [this](Timer::StartId /*start*/) { onCall(); })
        {
        }

        void onCall()
        {
            ++callsNb;
            entered.notify();
            os::SleepMs(CALL_MS);
            // The destructor waits outside the lock of the list, or these block for ever. Its own
            // start does nothing, or the thread of the manager would call it again at once,
            // before the destructor sees the end of this call
            self->startPeriodic(1ms, Timer::First::NOW);
            other.timer.startOnce(1ms);
            isEnded = true;
        }

        os::Notification entered;
        std::atomic<int> callsNb = 0;
        std::atomic<bool> isEnded = false;
        CountedTimer other;
        std::optional<Timer> timer;
        Timer *self = &*timer;
    };

    TEST(TimerManagerTest, DestructionWaitsForTheCallback)
    {
        TimerManager manager;
        manager.start(os::TestConfig());
        SlowTimer slow(manager);
        slow.self->startOnce(1ms);
        ASSERT_TRUE(WaitFor(slow.entered));

        // Destroyed by the thread of the test, while the one of the manager calls
        slow.timer.reset();

        EXPECT_TRUE(slow.isEnded);
        // The start of the callback did not outlive the timer: the other one, started after it,
        // is called, and the destroyed one is not
        EXPECT_TRUE(WaitFor(slow.other.called));
        os::SleepMs(SETTLE_MS);
        EXPECT_EQ(slow.callsNb, 1);
    }

    TEST(TimerManagerTest, ManyThreadsStartAndStop)
    {
        constexpr std::size_t TIMERS_NB = 8;
        constexpr int THREADS_NB = 4;
        constexpr int ROUNDS_NB = 2000;

        /** @brief The timers, and the next of them that a thread takes */
        struct Shared
        {
            explicit Shared(AbsTimerManager &manager)
                : counted{CountedTimer(manager),
                          CountedTimer(manager),
                          CountedTimer(manager),
                          CountedTimer(manager),
                          CountedTimer(manager),
                          CountedTimer(manager),
                          CountedTimer(manager),
                          CountedTimer(manager)}
            {
            }

            std::array<CountedTimer, TIMERS_NB> counted;
            std::atomic<std::size_t> next = 0;
        };
        TimerManager manager;
        manager.start(os::TestConfig());
        Shared shared(manager);

        os::RunInThreads(THREADS_NB, [&shared]() {
            for (int round = 0; round < ROUNDS_NB; ++round)
            {
                const std::size_t taken = shared.next++;
                Timer &timer = shared.counted.at(taken % TIMERS_NB).timer;
                if ((taken / TIMERS_NB) % 2 == 0)
                {
                    timer.startOnce(1ms);
                }
                else
                {
                    timer.stop();
                }
            }
        });

        for (CountedTimer &counted : shared.counted)
        {
            counted.timer.stop();
            EXPECT_FALSE(counted.timer.isRunning());
        }
        // The manager still calls each of them. A stale call may notify first
        for (CountedTimer &counted : shared.counted)
        {
            const int before = counted.currentNb;
            counted.timer.startOnce(1ms);
            while (counted.currentNb == before)
            {
                ASSERT_TRUE(WaitFor(counted.called));
            }
        }
    }

    /** @brief Timers destroyed by several threads, while the manager may call them */
    class DestroyedWhileCalled
    {
      public:
        static constexpr int THREADS_NB = 4;
        static constexpr int TIMERS_NB = 100;

        /** @brief How many sleeps of 0, 1, 2... ms before a destruction */
        static constexpr int SLEEPS_NB = 5;

        explicit DestroyedWhileCalled(AbsTimerManager &manager)
            : m_manager(manager),
              m_slots(static_cast<std::size_t>(THREADS_NB) * TIMERS_NB)
        {
        }

        /** @brief Create, start, then destroy each timer of a thread, one at a time */
        void runThread()
        {
            const int thread = m_nextThread++;
            for (int idx = 0; idx < TIMERS_NB; ++idx)
            {
                Slot &slot = m_slots.at((static_cast<std::size_t>(thread) * TIMERS_NB) +
                                        static_cast<std::size_t>(idx));
                slot.test = this;
                slot.timer.emplace(m_manager, [&slot](Timer::StartId /*start*/) { slot.onCall(); });
                slot.self = &*slot.timer;
                slot.self->startOnce(1ms);
                // Destroyed before its call, during it, or after it: a call is due after 1 ms and
                // a tick at most
                os::SleepMs(idx % SLEEPS_NB);
                slot.timer.reset();
                // No call is in progress once the destructor has returned
                if (slot.isInCall)
                {
                    ++lateCallsNb;
                }
                slot.isDestroyed = true;
            }
        }

        // NOLINTBEGIN(misc-non-private-member-variables-in-classes): read by the test
        std::atomic<int> callsNb = 0;

        /** @brief The calls after a destructor has returned, or in progress when it returns */
        std::atomic<int> lateCallsNb = 0;
        // NOLINTEND(misc-non-private-member-variables-in-classes)

      private:
        /** @brief The place of a timer, which outlives it */
        struct Slot
        {
            /** @brief Count the call, then start the timer again, while it is destroyed too */
            void onCall()
            {
                isInCall = true;
                ++test->callsNb;
                if (isDestroyed)
                {
                    ++test->lateCallsNb;
                }
                // Long enough for the destructor to come during the call, then restarted
                os::SleepMs(1);
                self->startOnce(1ms);
                isInCall = false;
            }

            DestroyedWhileCalled *test = nullptr;
            Timer *self = nullptr;
            std::atomic<bool> isDestroyed = false;
            std::atomic<bool> isInCall = false;
            std::optional<Timer> timer;
        };

        AbsTimerManager &m_manager;
        std::atomic<int> m_nextThread = 0;
        std::vector<Slot> m_slots;
    };

    TEST(TimerManagerTest, DestroyedWhileCalledIsNeverCalledAfter)
    {
        TimerManager manager;
        manager.start(os::TestConfig());
        DestroyedWhileCalled timers(manager);

        os::RunInThreads(DestroyedWhileCalled::THREADS_NB, [&timers]() { timers.runThread(); });

        EXPECT_GT(timers.callsNb, 0);
        EXPECT_EQ(timers.lateCallsNb, 0);
    }

} // namespace
} // namespace act::timer
