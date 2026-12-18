// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_timer.cpp
 * @brief Unit tests of the timers through ManualTimerManager: calls never early, periods without
 *        drift, the first call at once, the order, the numbers of the starts, the callbacks, the
 *        destruction, and the hooks of the manager for the tests.
 */

#include "act_foundation/pointer_callback.hpp"
#include "act_os/clock.hpp"
#include "act_timer/abs_timer_manager.hpp"
#include "act_timer/manual_timer_manager.hpp"
#include "act_timer/timer.hpp"

#include "recorder.hpp"

#include <chrono>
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

    using Calls = std::vector<os::Clock::duration>;
    using Callback = foundation::PointerCallback<>;

    /** @brief The time of the manager of the tests when they start */
    constexpr os::Clock::time_point START(1000ms);

    /** @brief Get a time from the zero of the clock */
    constexpr os::Clock::time_point At(os::Clock::duration time)
    {
        return os::Clock::time_point(time);
    }

    class TimerTest : public testing::Test
    {
      protected:
        /** @brief Move the time to a time, with a pass at each deadline */
        void advanceTo(os::Clock::duration time)
        {
            m_manager.advance(At(time) - m_manager.now());
        }

        /** @brief Set the time, then make one pass */
        void passAt(os::Clock::duration time)
        {
            m_manager.setNow(At(time));
            m_manager.runDue();
        }

        // NOLINTBEGIN(cppcoreguidelines-non-private-member-variables-in-classes): for the tests
        ManualTimerManager m_manager{START};
        Recorder m_recorder{m_manager};
        Timer m_timer{m_manager, [this](Timer::StartId start) { m_recorder.onCall(start); }};
        // NOLINTEND(cppcoreguidelines-non-private-member-variables-in-classes)
    };

    TEST_F(TimerTest, OnceNeverEarly)
    {
        m_timer.startOnce(10ms);

        advanceTo(1010ms - 1us);
        EXPECT_TRUE(m_recorder.calls.empty());
        advanceTo(1010ms);
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
        advanceTo(1200ms);
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
    }

    TEST_F(TimerTest, OnceShortest)
    {
        static_assert(Timer::MIN_DELAY == 1ms);

        m_timer.startOnce(Timer::MIN_DELAY);

        advanceTo(1100ms);
        EXPECT_EQ(m_recorder.calls, Calls{1001ms});
    }

    TEST_F(TimerTest, PeriodicWithoutDrift)
    {
        m_timer.startPeriodic(100ms);

        advanceTo(1350ms);

        EXPECT_EQ(m_recorder.calls, (Calls{1100ms, 1200ms, 1300ms}));
        EXPECT_EQ(m_timer.missedPeriods(), 0);
    }

    TEST_F(TimerTest, PeriodicLateLessThanAPeriodKeepsPace)
    {
        m_timer.startPeriodic(100ms);

        passAt(1199ms);
        advanceTo(1250ms);

        EXPECT_EQ(m_recorder.calls, (Calls{1199ms, 1200ms}));
        EXPECT_EQ(m_timer.missedPeriods(), 0);
    }

    TEST_F(TimerTest, PeriodicLateSkipsMissedAndCountsThem)
    {
        m_timer.startPeriodic(100ms);

        // Late by 3 periods: the calls of 1200, 1300 and 1400 are dropped
        passAt(1400ms);
        EXPECT_EQ(m_recorder.calls, Calls{1400ms});
        EXPECT_EQ(m_timer.missedPeriods(), 3);
        // It starts again from the pass
        advanceTo(1500ms - 1us);
        EXPECT_EQ(m_recorder.calls, Calls{1400ms});
        advanceTo(1500ms);
        EXPECT_EQ(m_recorder.calls, (Calls{1400ms, 1500ms}));
        // Counted since the start
        passAt(1750ms);
        EXPECT_EQ(m_timer.missedPeriods(), 4);

        m_timer.startPeriodic(100ms);
        EXPECT_EQ(m_timer.missedPeriods(), 0);
    }

    TEST_F(TimerTest, FirstNowComesAtTheNextPass)
    {
        m_timer.startPeriodic(100ms, Timer::First::NOW);
        EXPECT_TRUE(m_recorder.calls.empty());

        m_manager.runDue();
        EXPECT_EQ(m_recorder.calls, Calls{1000ms});

        // The next ones as for a start without it
        advanceTo(1250ms);
        EXPECT_EQ(m_recorder.calls, (Calls{1000ms, 1100ms, 1200ms}));
    }

    TEST_F(TimerTest, FirstNowFromACallbackWaitsForTheNextPass)
    {
        RecordedTimer other(m_manager);
        m_recorder.action = [&other]() { other.timer.startPeriodic(100ms, Timer::First::NOW); };
        m_timer.startOnce(10ms);

        passAt(1010ms);
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
        EXPECT_TRUE(other.recorder.calls.empty());

        m_manager.runDue();
        EXPECT_EQ(other.recorder.calls, Calls{1010ms});
    }

    TEST_F(TimerTest, OrderByDeadlineThenStart)
    {
        std::vector<int> order;
        RecordedTimer first(m_manager, 1, &order);
        RecordedTimer second(m_manager, 2, &order);
        RecordedTimer third(m_manager, 3, &order);

        first.timer.startOnce(50ms);
        second.timer.startOnce(50ms);
        third.timer.startOnce(20ms);
        passAt(1100ms);
        EXPECT_EQ(order, (std::vector{3, 1, 2}));

        // The most overdue first, whatever its delay
        order.clear();
        first.timer.startOnce(100ms);
        m_manager.setNow(At(1300ms));
        second.timer.startOnce(10ms);
        passAt(1400ms);
        EXPECT_EQ(order, (std::vector{1, 2}));

        // A periodic timer put back in the list keeps the order of its start
        order.clear();
        first.timer.startPeriodic(10ms);
        second.timer.startOnce(20ms);
        advanceTo(1420ms);
        EXPECT_EQ(order, (std::vector{1, 1, 2}));
    }

    TEST_F(TimerTest, RestartRestarts)
    {
        m_timer.startOnce(100ms);
        m_manager.setNow(At(1050ms));

        m_timer.startOnce(100ms);

        advanceTo(1150ms - 1us);
        EXPECT_TRUE(m_recorder.calls.empty());
        advanceTo(1150ms);
        EXPECT_EQ(m_recorder.calls, Calls{1150ms});
    }

    TEST_F(TimerTest, StopStops)
    {
        m_timer.startPeriodic(100ms);
        advanceTo(1100ms);
        EXPECT_EQ(m_recorder.calls.size(), 1);

        m_timer.stop();

        advanceTo(1600ms);
        EXPECT_EQ(m_recorder.calls.size(), 1);
    }

    TEST_F(TimerTest, StopStoppedDoesNothing)
    {
        m_timer.stop();
        m_timer.stop();

        m_timer.startOnce(10ms);

        advanceTo(1100ms);
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
    }

    TEST_F(TimerTest, OnePassReadsTheTimeOnce)
    {
        bool isMoved = false;
        // The time moves during the first call: the timer is due again, but not in this pass
        m_recorder.action = [this, &isMoved]() {
            if (!isMoved)
            {
                isMoved = true;
                m_manager.setNow(At(1100ms));
            }
        };
        m_timer.startPeriodic(10ms);

        passAt(1060ms);

        EXPECT_EQ(m_recorder.calls.size(), 1);
    }

    TEST_F(TimerTest, StartBeforeAnyPass)
    {
        m_timer.startOnce(10ms);

        passAt(1010ms);

        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
    }

    TEST_F(TimerTest, IsRunning)
    {
        std::vector<bool> runningInCalls;
        m_recorder.action = [this, &runningInCalls]() {
            runningInCalls.push_back(m_timer.isRunning());
        };
        EXPECT_FALSE(m_timer.isRunning());

        m_timer.startOnce(10ms);
        EXPECT_TRUE(m_timer.isRunning());
        m_timer.stop();
        EXPECT_FALSE(m_timer.isRunning());

        m_timer.startOnce(10ms);
        advanceTo(1100ms);
        EXPECT_FALSE(m_timer.isRunning());

        m_timer.startPeriodic(10ms);
        advanceTo(1110ms);
        EXPECT_TRUE(m_timer.isRunning());

        // A single call has come when it is called, a periodic one is put back first
        EXPECT_EQ(runningInCalls, (std::vector{false, true}));
    }

    TEST_F(TimerTest, TakesALambda)
    {
        class Owner
        {
          public:
            explicit Owner(AbsTimerManager &manager)
                : m_timer(manager, [this](Timer::StartId /*start*/) { ++m_callsNb; })
            {
                m_timer.startPeriodic(10ms);
            }

            [[nodiscard]] int callsNb() const
            {
                return m_callsNb;
            }

          private:
            int m_callsNb = 0;
            Timer m_timer;
        };
        const Owner owner(m_manager);

        advanceTo(1030ms);

        EXPECT_EQ(owner.callsNb(), 3);

        int first = 0;
        int second = 0;
        const auto onePointer = [&first](Timer::StartId /*start*/) { ++first; };
        const auto twoPointers = [&first, &second](Timer::StartId /*start*/) { first = second; };
        static_assert(std::is_constructible_v<Timer, AbsTimerManager &, decltype(onePointer)>);
        static_assert(!std::is_constructible_v<Timer, AbsTimerManager &, decltype(twoPointers)>);
        onePointer(0);
        twoPointers(0);
        EXPECT_EQ(first, second);
    }

    TEST_F(TimerTest, NeitherCopiedNorMoved)
    {
        static_assert(!std::is_copy_constructible_v<Timer>);
        static_assert(!std::is_copy_assignable_v<Timer>);
        static_assert(!std::is_move_constructible_v<Timer>);
        static_assert(!std::is_move_assignable_v<Timer>);
        static_assert(!std::is_copy_constructible_v<ManualTimerManager>);
        static_assert(!std::is_move_constructible_v<ManualTimerManager>);
    }

    class StartIdTest : public TimerTest
    {
      protected:
        /** @brief Get the number of the start of the last call */
        [[nodiscard]] Timer::StartId lastStart() const
        {
            return m_recorder.starts.back();
        }
    };

    TEST_F(StartIdTest, CallbackGetsTheStartId)
    {
        std::vector<bool> currentInCalls;
        // The recorder keeps the number before it runs the action
        m_recorder.action = [this, &currentInCalls]() {
            currentInCalls.push_back(m_timer.isCurrent(lastStart()));
        };
        m_timer.startPeriodic(100ms);

        advanceTo(1300ms);

        ASSERT_EQ(m_recorder.starts.size(), 3);
        EXPECT_EQ(m_recorder.starts.at(0), m_recorder.starts.at(1));
        EXPECT_EQ(m_recorder.starts.at(1), m_recorder.starts.at(2));
        EXPECT_EQ(currentInCalls, (std::vector{true, true, true}));
        EXPECT_TRUE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, EachStartHasItsNumber)
    {
        m_timer.startPeriodic(100ms);
        advanceTo(1200ms);
        m_timer.startOnce(10ms);
        advanceTo(1210ms);

        ASSERT_EQ(m_recorder.starts.size(), 3);
        EXPECT_EQ(m_recorder.starts.at(0), m_recorder.starts.at(1));
        EXPECT_NE(m_recorder.starts.at(1), m_recorder.starts.at(2));
    }

    TEST_F(StartIdTest, RestartMakesTheIdStale)
    {
        m_timer.startPeriodic(100ms);
        advanceTo(1100ms);
        const Timer::StartId first = lastStart();

        m_timer.startPeriodic(100ms);

        EXPECT_FALSE(m_timer.isCurrent(first));
        advanceTo(1200ms);
        EXPECT_NE(lastStart(), first);
        EXPECT_TRUE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, StopMakesTheIdStale)
    {
        m_timer.startPeriodic(100ms);
        advanceTo(1100ms);
        ASSERT_TRUE(m_timer.isCurrent(lastStart()));

        m_timer.stop();

        EXPECT_FALSE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, StopOfADoneTimerMakesTheIdStale)
    {
        m_timer.startOnce(10ms);
        advanceTo(1010ms);
        ASSERT_TRUE(m_timer.isCurrent(lastStart()));

        m_timer.stop();

        EXPECT_FALSE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, OnceStaysCurrentAfterItsCall)
    {
        m_timer.startOnce(10ms);
        advanceTo(1500ms);
        ASSERT_EQ(m_recorder.starts.size(), 1);
        EXPECT_TRUE(m_timer.isCurrent(lastStart()));

        m_timer.startOnce(10ms);

        EXPECT_FALSE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, CallbackRestartsItself)
    {
        m_recorder.action = [this]() { m_timer.startOnce(10ms); };
        m_timer.startOnce(10ms);

        advanceTo(1030ms);

        EXPECT_EQ(m_recorder.calls, (Calls{1010ms, 1020ms, 1030ms}));
        EXPECT_NE(m_recorder.starts.at(0), m_recorder.starts.at(1));
        // Each call started it again after it received its number
        EXPECT_FALSE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, CallbackStopsItself)
    {
        m_recorder.action = [this]() { m_timer.stop(); };
        m_timer.startPeriodic(100ms);

        advanceTo(1500ms);

        EXPECT_EQ(m_recorder.calls, Calls{1100ms});
        EXPECT_FALSE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, CallbackStartsAnother)
    {
        RecordedTimer other(m_manager);
        m_recorder.action = [&other]() { other.timer.startOnce(10ms); };
        m_timer.startOnce(10ms);

        advanceTo(1100ms);

        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
        EXPECT_EQ(other.recorder.calls, Calls{1020ms});
    }

    TEST_F(StartIdTest, CallbackStopsAnotherDueInTheSamePass)
    {
        RecordedTimer other(m_manager);
        m_recorder.action = [&other]() { other.timer.stop(); };
        m_timer.startOnce(10ms);
        other.timer.startOnce(10ms);

        passAt(1100ms);
        EXPECT_EQ(m_recorder.calls.size(), 1);
        EXPECT_TRUE(other.recorder.calls.empty());
        advanceTo(1500ms);
        EXPECT_TRUE(other.recorder.calls.empty());
    }

    TEST_F(StartIdTest, StopBeforeTheLastCheckDropsTheCall)
    {
        // What another thread does while a callback runs: the check comes after
        RecordedTimer other(m_manager);
        m_recorder.action = [this]() { m_timer.startOnce(100ms); };
        m_timer.startOnce(10ms);
        other.timer.startOnce(10ms);
        // After the start made by the first callback
        m_manager.afterNextStartOrStop(Callback::Of([&other]() { other.timer.stop(); }));

        passAt(1010ms);

        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
        EXPECT_TRUE(other.recorder.calls.empty());
    }

    TEST_F(StartIdTest, StopAfterTheLastCheckGivesAStaleCall)
    {
        m_manager.beforeNextCall(Callback::Of([this]() { m_timer.stop(); }));
        m_timer.startPeriodic(10ms);

        advanceTo(1100ms);

        // Called once, with a number no longer current, then never again
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
        EXPECT_FALSE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, RestartAfterTheLastCheckGivesAStaleCall)
    {
        m_manager.beforeNextCall(Callback::Of([this]() { m_timer.startOnce(10ms); }));
        m_timer.startOnce(10ms);

        advanceTo(1010ms);
        ASSERT_EQ(m_recorder.calls, Calls{1010ms});
        EXPECT_FALSE(m_timer.isCurrent(lastStart()));

        // The hook runs once
        advanceTo(1020ms);
        EXPECT_EQ(m_recorder.calls, (Calls{1010ms, 1020ms}));
        EXPECT_TRUE(m_timer.isCurrent(lastStart()));
    }

    TEST_F(StartIdTest, DestroyedTimerIsNeverCalled)
    {
        RecordedTimer after(m_manager);
        Recorder destroyed(m_manager);
        m_timer.startOnce(10ms);
        {
            Timer timer(m_manager, [&destroyed](Timer::StartId start) { destroyed.onCall(start); });
            timer.startPeriodic(10ms, Timer::First::NOW);
        }
        after.timer.startOnce(10ms);

        advanceTo(1100ms);

        EXPECT_TRUE(destroyed.calls.empty());
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
        EXPECT_EQ(after.recorder.calls, Calls{1010ms});
    }

    TEST_F(StartIdTest, DestroyedByACallbackInTheSamePassIsNeverCalled)
    {
        std::optional<RecordedTimer> destroyed(std::in_place, m_manager);
        bool isDestroyedCalled = false;
        destroyed->recorder.action = [&isDestroyedCalled]() { isDestroyedCalled = true; };
        m_recorder.action = [&destroyed]() { destroyed.reset(); };
        m_timer.startOnce(10ms);
        destroyed->timer.startOnce(10ms);

        passAt(1100ms);

        EXPECT_EQ(m_recorder.calls.size(), 1);
        EXPECT_FALSE(isDestroyedCalled);
    }

    class ManualTimerManagerTest : public TimerTest
    {
      protected:
        // NOLINTBEGIN(cppcoreguidelines-non-private-member-variables-in-classes): for the hooks
        std::vector<bool> m_currentInHooks;
        int m_hooksNb = 0;
        Calls m_hooksAt;
        // NOLINTEND(cppcoreguidelines-non-private-member-variables-in-classes)
    };

    TEST_F(ManualTimerManagerTest, AdvanceStopsAtEachDeadline)
    {
        ManualTimerManager manager;
        RecordedTimer periodic(manager);
        periodic.timer.startPeriodic(10ms);

        manager.advance(35ms);

        EXPECT_EQ(periodic.recorder.calls, (Calls{10ms, 20ms, 30ms}));
        EXPECT_EQ(manager.now(), At(35ms));
    }

    TEST_F(ManualTimerManagerTest, AdvanceMakesManyPassesAtTheSameTime)
    {
        // A callback that starts its timer with First::NOW, a few times
        m_recorder.action = [this]() {
            if (m_recorder.calls.size() < ManualTimerManager::MOST_PASSES)
            {
                m_timer.startPeriodic(10ms, Timer::First::NOW);
            }
            else
            {
                m_timer.stop();
            }
        };
        m_timer.startOnce(10ms);

        advanceTo(1100ms);

        EXPECT_EQ(m_recorder.calls.size(), ManualTimerManager::MOST_PASSES);
        EXPECT_EQ(m_recorder.calls.back(), 1010ms);
    }

    TEST_F(ManualTimerManagerTest, AdvanceCallsWhatIsOverdueAtOnce)
    {
        m_timer.startOnce(10ms);
        m_manager.setNow(At(1050ms));

        m_manager.advance(0ms);

        EXPECT_EQ(m_recorder.calls, Calls{1050ms});
    }

    TEST_F(ManualTimerManagerTest, SetNowMakesNoPass)
    {
        m_timer.startOnce(10ms);

        m_manager.setNow(At(1100ms));
        EXPECT_TRUE(m_recorder.calls.empty());
        EXPECT_EQ(m_manager.now(), At(1100ms));

        m_manager.runDue();
        EXPECT_EQ(m_recorder.calls, Calls{1100ms});
    }

    TEST_F(ManualTimerManagerTest, NowFollowsTheTimeOfTheTest)
    {
        EXPECT_EQ(m_manager.now(), START);
        EXPECT_EQ(ManualTimerManager().now(), os::Clock::time_point());

        m_manager.setNow(At(1005ms));
        EXPECT_EQ(m_manager.now(), At(1005ms));
        m_manager.advance(7ms);
        EXPECT_EQ(m_manager.now(), At(1012ms));
    }

    TEST_F(ManualTimerManagerTest, BeforeNextStartOrStopRunsOnceBeforeIt)
    {
        m_timer.startOnce(10ms);
        advanceTo(1010ms);
        m_manager.beforeNextStartOrStop(Callback::Of(
            [this]() { m_currentInHooks.push_back(m_timer.isCurrent(m_recorder.starts.back())); }));

        m_timer.startOnce(10ms);
        m_timer.stop();

        // Once, while the number is still the one of the last call
        EXPECT_EQ(m_currentInHooks, std::vector{true});
        EXPECT_FALSE(m_timer.isCurrent(m_recorder.starts.back()));
    }

    TEST_F(ManualTimerManagerTest, AfterNextStartOrStopRunsOnceAfterIt)
    {
        m_manager.afterNextStartOrStop(Callback::Of([this]() {
            ++m_hooksNb;
            // The timer is started already: its call comes in the hook
            advanceTo(1010ms);
        }));

        m_timer.startOnce(10ms);
        m_timer.startOnce(10ms);

        EXPECT_EQ(m_hooksNb, 1);
        EXPECT_EQ(m_recorder.calls, Calls{1010ms});
    }

    TEST_F(ManualTimerManagerTest, BeforeNextCallRunsOnceBeforeTheCall)
    {
        m_manager.beforeNextCall(Callback::Of([this]() {
            m_hooksAt.push_back(m_manager.now().time_since_epoch());
            m_hooksNb = static_cast<int>(m_recorder.calls.size());
        }));
        m_timer.startPeriodic(10ms);

        advanceTo(1030ms);

        EXPECT_EQ(m_hooksAt, Calls{1010ms});
        EXPECT_EQ(m_hooksNb, 0);
        EXPECT_EQ(m_recorder.calls.size(), 3);
    }

    /** @brief A manager that counts its wakes, with a time and a precision set by the test */
    class ProbeTimerManager final : public AbsTimerManager
    {
      public:
        explicit ProbeTimerManager(os::Clock::duration precision = os::Clock::duration::zero())
            : AbsTimerManager(precision)
        {
        }

        using AbsTimerManager::nextDeadline;
        using AbsTimerManager::runDue;

        // NOLINTBEGIN(cppcoreguidelines-non-private-member-variables-in-classes): for the tests
        os::Clock::time_point time = START;
        int wakesNb = 0;
        // NOLINTEND(cppcoreguidelines-non-private-member-variables-in-classes)

      private:
        [[nodiscard]] os::Clock::time_point readClock() const override
        {
            return time;
        }

        void wake() override
        {
            ++wakesNb;
        }

        [[nodiscard]] bool isPassThread() const override
        {
            return true;
        }
    };

    TEST(TimerManagerCoreTest, NextDeadlineFollowsTheFirst)
    {
        ProbeTimerManager manager;
        RecordedTimer first(manager);
        RecordedTimer second(manager);
        EXPECT_EQ(manager.nextDeadline(), os::Clock::time_point::max());

        first.timer.startOnce(100ms);
        EXPECT_EQ(manager.nextDeadline(), At(1100ms));
        second.timer.startOnce(50ms);
        EXPECT_EQ(manager.nextDeadline(), At(1050ms));
        second.timer.stop();
        EXPECT_EQ(manager.nextDeadline(), At(1100ms));

        manager.time = At(1100ms);
        manager.runDue();
        EXPECT_EQ(manager.nextDeadline(), os::Clock::time_point::max());
    }

    TEST(TimerManagerCoreTest, WakesOnlyWhenAStartIsFirst)
    {
        ProbeTimerManager manager;
        RecordedTimer first(manager);
        RecordedTimer second(manager);

        first.timer.startOnce(100ms);
        EXPECT_EQ(manager.wakesNb, 1);
        second.timer.startOnce(200ms);
        EXPECT_EQ(manager.wakesNb, 1);
        second.timer.startPeriodic(50ms);
        EXPECT_EQ(manager.wakesNb, 2);
        // The same deadline as the first, started after it
        first.timer.startOnce(50ms);
        EXPECT_EQ(manager.wakesNb, 2);
        first.timer.stop();
        second.timer.stop();
        EXPECT_EQ(manager.wakesNb, 2);
    }

    TEST(TimerManagerCoreTest, AddsItsPrecisionToEachDelay)
    {
        ProbeTimerManager manager(1ms);
        RecordedTimer once(manager);
        RecordedTimer periodic(manager);

        once.timer.startOnce(10ms);
        EXPECT_EQ(manager.nextDeadline(), At(1011ms));
        once.timer.stop();
        periodic.timer.startPeriodic(100ms, Timer::First::NOW);
        EXPECT_EQ(manager.nextDeadline(), At(1001ms));

        // Each next deadline is the previous one plus the period
        manager.time = At(1001ms);
        manager.runDue();
        EXPECT_EQ(manager.nextDeadline(), At(1101ms));
        // Late: from the pass, plus the precision as at the start
        manager.time = At(1350ms);
        manager.runDue();
        EXPECT_EQ(manager.nextDeadline(), At(1451ms));
        EXPECT_EQ(periodic.timer.missedPeriods(), 2);
    }

#ifndef NDEBUG

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH
    TEST(TimerDeathTest, DelayUnderAMillisecondAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        ManualTimerManager manager;
        RecordedTimer recorded(manager);

        EXPECT_DEATH(recorded.timer.startOnce(1ms - 1us), "1 ms at least");
        EXPECT_DEATH(recorded.timer.startOnce(0ms), "1 ms at least");
    }

    TEST(TimerDeathTest, PeriodUnderAMillisecondAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        ManualTimerManager manager;
        RecordedTimer recorded(manager);

        EXPECT_DEATH(recorded.timer.startPeriodic(1ms - 1us), "1 ms at least");
        EXPECT_DEATH(recorded.timer.startPeriodic(0ms, Timer::First::NOW), "1 ms at least");
    }

    TEST(TimerDeathTest, DelayOverAHundredYearsAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        ManualTimerManager manager;
        RecordedTimer recorded(manager);
        // The longest is accepted
        recorded.timer.startOnce(Timer::MAX_DELAY);
        recorded.timer.startPeriodic(Timer::MAX_DELAY);

        EXPECT_DEATH(recorded.timer.startOnce(Timer::MAX_DELAY + 1us), "100 years at most");
        EXPECT_DEATH(recorded.timer.startOnce(os::Clock::duration::max()), "100 years at most");
        EXPECT_DEATH(recorded.timer.startPeriodic(os::Clock::duration::max()), "100 years at most");
    }

    TEST(TimerDeathTest, EndlessPassesAtTheSameTimeAssert)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        ManualTimerManager manager;
        std::optional<RecordedTimer> recorded(std::in_place, manager);
        recorded->recorder.action = [&recorded]() {
            recorded->timer.startPeriodic(10ms, Timer::First::NOW);
        };
        recorded->timer.startOnce(10ms);

        EXPECT_DEATH(manager.advance(100ms), "the time cannot move");

        recorded.reset();
    }

    TEST(TimerDeathTest, DestroyedInItsCallbackAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        ManualTimerManager manager;
        std::optional<RecordedTimer> own(std::in_place, manager);
        own->recorder.action = [&own]() { own.reset(); };
        own->timer.startOnce(10ms);

        EXPECT_DEATH(manager.advance(100ms), "not destroyed by its own callback");
    }

    TEST(TimerDeathTest, ManagerDestroyedBeforeItsTimerAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        std::optional<ManualTimerManager> manager(std::in_place);
        std::optional<RecordedTimer> recorded(std::in_place, *manager);

        EXPECT_DEATH(manager.reset(), "destroyed after its timers");

        recorded.reset();
        manager.reset();
    }

    TEST(TimerDeathTest, TimeThatGoesBackAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        ManualTimerManager manager(START);

        EXPECT_DEATH(manager.setNow(START - 1us), "does not go back");
        EXPECT_DEATH(manager.advance(-1us), "does not go back");
    }
    // NOLINTEND(readability-function-cognitive-complexity)

#endif

} // namespace
} // namespace act::timer
