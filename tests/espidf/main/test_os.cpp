// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_os.cpp
 * @brief The checks of act_os on both cores: critical section, notification, clock, thread and
 *        mutexes
 */

#include "act_os/clock.hpp"
#include "act_os/critical_section.hpp"
#include "act_os/mutex.hpp"
#include "act_os/notification.hpp"
#include "act_os/recursive_mutex.hpp"
#include "act_os/thread.hpp"

#include "checks.hpp"
#include "harness.hpp"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <mutex>
#include <string>

namespace act::espidf_tests
{
namespace
{

    using namespace std::chrono_literals;
    using os::Clock;

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): shared with the interrupts

    /** @brief Used before main, by the constructor below */
    constinit os::CriticalSection EARLY_SECTION;
    constinit os::Mutex EARLY_MUTEX;
    constinit os::Notification EARLY_NOTIFICATION;
    os::ThreadStack<STACK_BYTES> earlyStack;
    os::Thread earlyThread;
    std::atomic<bool> isEarlyThreadRun = false;

    /** @brief What the constructor below saw */
    struct EarlyUse
    {
        EarlyUse()
            : isBeforeScheduler(xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
        {
            const bool wasUnmasked = xPortCanYield();
            couldYield = wasUnmasked;
            {
                const std::lock_guard lock(EARLY_SECTION);
                isMasked = !xPortCanYield();
            }
            isMaskAsBefore = xPortCanYield() == wasUnmasked;
            {
                const std::lock_guard lock(EARLY_MUTEX);
            }
            time = Clock::now();
            EARLY_NOTIFICATION.notify();
            // Runs once the scheduler starts, joined by the check
            earlyThread.start(
                {.name = "early", .priority = TASK_PRIORITY + 1, .stack = earlyStack},
                []() { isEarlyThreadRun = xTaskGetSchedulerState() == taskSCHEDULER_RUNNING; });
            isMaskAfterThread = xPortCanYield() == wasUnmasked;
        }

        bool isBeforeScheduler = false;

        /** @brief Whether the interrupts were unmasked, which the section must mask */
        bool couldYield = false;

        bool isMasked = false;
        bool isMaskAsBefore = false;
        bool isMaskAfterThread = false;
        Clock::time_point time;
    };

    EarlyUse EARLY_USE;

    constinit os::CriticalSection SECTION;
    constinit os::CriticalSection INNER_SECTION;

    /** @brief Incremented under SECTION by both cores and their interrupts, without an atomic */
    volatile std::uint32_t sectionCount = 0;
    volatile std::uint32_t innerCount = 0;
    std::atomic<std::uint32_t> interruptAddsNb = 0;

    os::Notification fromInterrupt;
    std::atomic<bool> isNotifying = false;
    std::atomic<std::uint32_t> interruptNotifiesNb = 0;

    /** @brief The last time read by any core, or interrupt */
    std::atomic<std::int64_t> lastTime = 0;
    std::atomic<std::uint32_t> timeBackNb = 0;

    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    constexpr std::uint32_t INTERRUPT_ADDS = 20;

    /** @brief How often a task takes the inner section too */
    constexpr std::uint32_t INNER_EVERY = 64;

    /** @brief Read the clock, and check it against the last time read anywhere */
    void CheckTime()
    {
        const std::int64_t before = lastTime.load();
        const std::int64_t now = Clock::now().time_since_epoch().count();
        if (now < before)
        {
            ++timeBackNb;
        }
        std::int64_t last = before;
        while (last < now && !lastTime.compare_exchange_weak(last, now))
        {
        }
    }

    void AddInInterrupt()
    {
        {
            const std::lock_guard lock(SECTION);
            for (std::uint32_t count = 0; count < INTERRUPT_ADDS; ++count)
            {
                sectionCount = sectionCount + 1;
            }
            const std::lock_guard inner(INNER_SECTION);
            innerCount = innerCount + 1;
        }
        interruptAddsNb += INTERRUPT_ADDS;
        CheckTime();
    }

    void NotifyInInterrupt()
    {
        if (isNotifying)
        {
            fromInterrupt.notify();
            ++interruptNotifiesNb;
        }
    }

    void CheckBeforeTheScheduler()
    {
        earlyThread.join();
        const bool isNotified = EARLY_NOTIFICATION.waitUntil(Clock::now());
        Report("before_the_scheduler",
               EARLY_USE.isBeforeScheduler && EARLY_USE.couldYield && EARLY_USE.isMasked &&
                   EARLY_USE.isMaskAsBefore && EARLY_USE.isMaskAfterThread && isNotified &&
                   isEarlyThreadRun && EARLY_USE.time.time_since_epoch() > 0us,
               std::format("before {} unmasked {} masked {} mask_as_before {} mask_after_thread {} "
                           "notified {} thread_run {} time {} us",
                           EARLY_USE.isBeforeScheduler,
                           EARLY_USE.couldYield,
                           EARLY_USE.isMasked,
                           EARLY_USE.isMaskAsBefore,
                           EARLY_USE.isMaskAfterThread,
                           isNotified,
                           isEarlyThreadRun.load(),
                           EARLY_USE.time.time_since_epoch().count()));
    }

    void CheckCriticalSection()
    {
        constexpr std::uint32_t taskAddsNb = 200000;
        sectionCount = 0;
        innerCount = 0;
        interruptAddsNb = 0;
        SetTickCall(0, &AddInInterrupt);
        SetTickCall(1, &AddInInterrupt);

        std::array<std::uint32_t, 2> cores{};
        RunInTasks(2, [&cores](int index) {
            cores.at(index) = xPortGetCoreID();
            for (std::uint32_t count = 0; count < taskAddsNb; ++count)
            {
                const std::lock_guard lock(SECTION);
                sectionCount = sectionCount + 1;
                if (count % INNER_EVERY == 0)
                {
                    // Two different ones nested
                    const std::lock_guard inner(INNER_SECTION);
                    innerCount = innerCount + 1;
                }
            }
        });

        SetTickCall(0, nullptr);
        SetTickCall(1, nullptr);
        SleepTicks(2);
        const std::uint32_t expected = (2 * taskAddsNb) + interruptAddsNb;
        const std::uint32_t expectedInner = (2 * ((taskAddsNb + INNER_EVERY - 1) / INNER_EVERY)) +
                                            (interruptAddsNb / INTERRUPT_ADDS);
        const std::string detail =
            std::format("count {} of {}, inner {} of {}, {} from interrupts, cores {} {}",
                        static_cast<std::uint32_t>(sectionCount),
                        expected,
                        static_cast<std::uint32_t>(innerCount),
                        expectedInner,
                        interruptAddsNb.load(),
                        cores[0],
                        cores[1]);
        Report("critical_section_two_cores_and_interrupts",
               sectionCount == expected && innerCount == expectedInner && interruptAddsNb > 0 &&
                   cores[0] == 0 && cores[1] == 1 && xPortCanYield(),
               detail);
    }

    void CheckNotificationAcrossCores()
    {
        constexpr int roundTripsNb = 20000;
        os::Notification ping;
        os::Notification pong;
        std::atomic<int> answersNb = 0;
        RunInTasks(2, [&](int index) {
            for (int count = 0; count < roundTripsNb; ++count)
            {
                if (index == 0)
                {
                    ping.notify();
                    pong.wait();
                }
                else
                {
                    ping.wait();
                    ++answersNb;
                    pong.notify();
                }
            }
        });
        Report("notification_across_cores",
               answersNb == roundTripsNb,
               std::format("{} round trips of {}", answersNb.load(), roundTripsNb));
    }

    void CheckNotificationFromInterrupt()
    {
        constexpr int wakesNb = 30;
        for (BaseType_t waiterCore = 0; waiterCore < 2; ++waiterCore)
        {
            const BaseType_t interruptCore = 1 - waiterCore;
            int notifiedNb = 0;
            bool isInTask = true;
            interruptNotifiesNb = 0;
            RunInTasks(2, [&](int index) {
                if (index != waiterCore)
                {
                    return;
                }
                SetTickCall(interruptCore, &NotifyInInterrupt);
                isNotifying = true;
                for (int count = 0; count < wakesNb; ++count)
                {
                    if (fromInterrupt.waitUntil(Clock::now() + 1s))
                    {
                        ++notifiedNb;
                    }
                    isInTask = isInTask && xPortInIsrContext() == pdFALSE;
                }
                isNotifying = false;
                SetTickCall(interruptCore, nullptr);
            });
            SleepTicks(2);
            static_cast<void>(fromInterrupt.waitUntil(Clock::now()));

            Report(std::format("notification_from_interrupt_of_core_{}_to_core_{}",
                               interruptCore,
                               waiterCore),
                   notifiedNb == wakesNb && isInTask,
                   std::format("{} wakes of {}, {} notifies",
                               notifiedNb,
                               wakesNb,
                               interruptNotifiesNb.load()));
        }
    }

    void CheckWaitUntilNeverEarly()
    {
        static constexpr std::array<Clock::duration, 11>
            DELAYS{0us, 1us, 50us, 999us, 1ms, 1001us, 9999us, 10ms, 10001us, 15ms, 25ms};
        constexpr int roundsNb = 4;
        std::array<int, 2> earlyNb{};
        std::array<int, 2> notifiedNb{};
        std::array<Clock::duration, 2> mostLate{};
        RunInTasks(2, [&](int index) {
            os::Notification never;
            for (int round = 0; round < roundsNb; ++round)
            {
                for (const Clock::duration delay : DELAYS)
                {
                    const Clock::time_point deadline = Clock::now() + delay;
                    if (never.waitUntil(deadline))
                    {
                        ++notifiedNb.at(index);
                    }
                    const Clock::time_point back = Clock::now();
                    if (back < deadline)
                    {
                        ++earlyNb.at(index);
                    }
                    mostLate.at(index) = std::max(mostLate.at(index), back - deadline);
                }
                // Out of step with the tick, for the next round
                vTaskDelay(1);
                const Clock::time_point shifted = Clock::now() + 1700us * (round + 1);
                while (Clock::now() < shifted)
                {
                }
            }
        });
        Report("wait_until_never_early",
               earlyNb[0] == 0 && earlyNb[1] == 0 && notifiedNb[0] == 0 && notifiedNb[1] == 0,
               std::format("early {} {}, notified {} {}, latest {} us {} us (tick {} us)",
                           earlyNb[0],
                           earlyNb[1],
                           notifiedNb[0],
                           notifiedNb[1],
                           mostLate[0].count(),
                           mostLate[1].count(),
                           std::chrono::microseconds(1s).count() / configTICK_RATE_HZ));
    }

    void CheckClockAcrossCores()
    {
        constexpr int readsNb = 200000;
        timeBackNb = 0;
        lastTime = 0;
        SetTickCall(0, &CheckTime);
        SetTickCall(1, &CheckTime);
        RunInTasks(2, [](int /*index*/) {
            for (int count = 0; count < readsNb; ++count)
            {
                CheckTime();
            }
        });
        SetTickCall(0, nullptr);
        SetTickCall(1, nullptr);
        SleepTicks(2);

        // The same counter as esp_timer_get_time()
        const std::int64_t before = esp_timer_get_time();
        const std::int64_t now = Clock::now().time_since_epoch().count();
        const std::int64_t after = esp_timer_get_time();
        Report("clock_never_back_across_cores",
               timeBackNb == 0 && before <= now && now <= after && Clock::PRECISION == 1us,
               std::format("{} times back, {} <= {} <= {}", timeBackNb.load(), before, now, after));
    }

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): the memory of the threads
    os::ThreadStack<STACK_BYTES> threadStack;
    os::Thread thread;

    /** @brief How long the body of the next thread works */
    std::atomic<std::int64_t> busyUs = 0;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    /** @brief What the body of a thread saw */
    struct ThreadSeen
    {
        BaseType_t core = -1;
        bool isCurrent = false;
    };

    void CheckThreadOnEachCore()
    {
        // Started and joined again and again, from each core: its memory is used again at once
        constexpr int startsNb = 30;
        int wrongNb = 0;
        for (int joinerCore = 0; joinerCore < 2; ++joinerCore)
        {
            RunInTasks(2, [&wrongNb, joinerCore](int index) {
                if (index != joinerCore)
                {
                    return;
                }
                for (int count = 0; count < startsNb; ++count)
                {
                    const BaseType_t core = count % 3 == 2 ? tskNO_AFFINITY : count % 3;
                    ThreadSeen seen;
                    thread.start({.name = "checked",
                                  .priority = TASK_PRIORITY + 1,
                                  .stack = threadStack,
                                  .core = core},
                                 [&seen]() {
                                     seen.core = xPortGetCoreID();
                                     seen.isCurrent = thread.isCurrent();
                                 });
                    thread.join();
                    if (!seen.isCurrent || thread.isStarted() ||
                        (core != tskNO_AFFINITY && seen.core != core))
                    {
                        ++wrongNb;
                    }
                }
            });
        }
        Report("thread_on_each_core",
               wrongNb == 0,
               std::format("{} wrong of {} starts", wrongNb, 2 * startsNb));
    }

    void CheckJoinWhileNotified()
    {
        // The thread ends while the other core notifies it: the join must wait for the gives in
        // flight
        constexpr int startsNb = 300;
        os::Notification wake;
        std::atomic<bool> isRunning = true;
        std::atomic<int> notifiesNb = 0;
        int returnsNb = 0;
        RunInTasks(2, [&](int index) {
            if (index == 1)
            {
                while (isRunning)
                {
                    wake.notify();
                    ++notifiesNb;
                }
                return;
            }
            for (int count = 0; count < startsNb; ++count)
            {
                // Above the notifier, on its core or on any
                thread.start({.name = "notified",
                              .priority = TASK_PRIORITY + 1,
                              .stack = threadStack,
                              .core = count % 2 == 0 ? 1 : tskNO_AFFINITY},
                             [&wake]() {
                                 for (int waitNb = 0; waitNb < 3; ++waitNb)
                                 {
                                     static_cast<void>(wake.waitUntil(Clock::now() + 100us));
                                 }
                             });
                thread.join();
                ++returnsNb;
            }
            isRunning = false;
        });
        Report("thread_join_while_notified",
               returnsNb == startsNb,
               std::format("{} joins, {} notifies", returnsNb, notifiesNb.load()));
    }

    void CheckRestartWhilePreempted()
    {
        // The thread shares its core with a task of its priority that yields again and again: it
        // is often switched out between its end and its suspension, and back in at once. Its join
        // must still delete it at once, as the next start uses its memory again
        constexpr int startsNb = 1000;
        constexpr std::int64_t mostBusyUs = 40;
        std::atomic<bool> isYielding = true;
        int leftNb = 0;
        RunInTasks(2, [&](int index) {
            if (index == 1)
            {
                while (isYielding)
                {
                    taskYIELD();
                }
                return;
            }
            SleepTicks(2);
            const UBaseType_t tasksNb = uxTaskGetNumberOfTasks();
            for (int count = 0; count < startsNb; ++count)
            {
                busyUs = count % mostBusyUs;
                thread.start({.name = "preempted",
                              .priority = TASK_PRIORITY,
                              .stack = threadStack,
                              .core = 1},
                             []() {
                                 const std::int64_t end = esp_timer_get_time() + busyUs;
                                 while (esp_timer_get_time() < end)
                                 {
                                 }
                             });
                thread.join();
                // A task deleted while it ran would wait for the idle task
                if (uxTaskGetNumberOfTasks() > tasksNb)
                {
                    ++leftNb;
                }
            }
            isYielding = false;
        });
        Report("thread_restart_while_preempted",
               leftNb == 0,
               std::format("{} restarts, {} left to the idle task", startsNb, leftNb));
    }

    void CheckMutexes()
    {
        constexpr int locksNb = 20000;
        constexpr int tasksNb = 3;
        constexpr int recursiveDepth = 3;
        os::Mutex mutex;
        os::RecursiveMutex recursive;
        int count = 0;
        int recursiveCount = 0;
        std::atomic<int> triedNb = 0;
        RunInTasks(tasksNb, [&](int /*index*/) {
            for (int round = 0; round < locksNb; ++round)
            {
                {
                    const std::lock_guard lock(mutex);
                    count = count + 1;
                }
                if (mutex.try_lock())
                {
                    ++triedNb;
                    count = count + 1;
                    mutex.unlock();
                }
                for (int depth = 0; depth < recursiveDepth; ++depth)
                {
                    recursive.lock();
                }
                recursiveCount = recursiveCount + 1;
                for (int depth = 0; depth < recursiveDepth; ++depth)
                {
                    recursive.unlock();
                }
            }
        });
        const int expected = (tasksNb * locksNb) + triedNb;
        Report("mutexes_under_contention",
               count == expected && recursiveCount == tasksNb * locksNb,
               std::format("{} of {}, recursive {} of {}",
                           count,
                           expected,
                           recursiveCount,
                           tasksNb * locksNb));
    }

} // namespace

void CheckOs()
{
    CheckBeforeTheScheduler();
    CheckCriticalSection();
    CheckNotificationAcrossCores();
    CheckNotificationFromInterrupt();
    CheckWaitUntilNeverEarly();
    CheckClockAcrossCores();
    CheckThreadOnEachCore();
    CheckJoinWhileNotified();
    CheckRestartWhilePreempted();
    CheckMutexes();
}

} // namespace act::espidf_tests
