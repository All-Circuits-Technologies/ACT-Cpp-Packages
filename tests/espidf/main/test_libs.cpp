// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_libs.cpp
 * @brief The checks of the libraries over act_os, on both cores: act_ao, act_stream and act_timer
 */

#include "act_ao/active_object.hpp"
#include "act_os/clock.hpp"
#include "act_os/thread.hpp"
#include "act_stream/stream.hpp"
#include "act_stream/stream_subscription.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "checks.hpp"
#include "harness.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

namespace act::espidf_tests
{
namespace
{

    using namespace std::chrono_literals;
    using os::Clock;

    constexpr std::size_t CAPACITY = 16;
    constexpr std::uint32_t INTERRUPT_VALUE = 1000;

    /** @brief How often a task posting to the active object lets it run */
    constexpr std::uint32_t PAUSE_EVERY = 256;

    /** @brief The lengths of the messages of each core */
    constexpr std::array<std::size_t, 2> LENGTHS{40, 60};

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): shared with the interrupts
    ao::ActiveObject<std::uint32_t, CAPACITY> fixedObject;
    os::ThreadStack<STACK_BYTES> objectStack;
    os::ThreadStack<STACK_BYTES> heapStack;
    os::ThreadStack<STACK_BYTES> timersStack;

    std::atomic<std::uint32_t> interruptPostsNb = 0;
    std::atomic<std::uint32_t> interruptAcceptedNb = 0;
    std::atomic<bool> isInterruptPosting = false;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    void PostInInterrupt()
    {
        if (!isInterruptPosting)
        {
            return;
        }
        ++interruptPostsNb;
        if (fixedObject.postEvent(INTERRUPT_VALUE))
        {
            ++interruptAcceptedNb;
        }
    }

    /** @brief What the handler of the active object counts. Only its thread writes it */
    struct Handled
    {
        std::uint32_t count = 0;
        std::uint64_t sum = 0;
    };

    void CheckActiveObject()
    {
        constexpr std::uint32_t postsNb = 20000;
        Handled handled;
        fixedObject.start(
            [&handled](const std::uint32_t &value) {
                ++handled.count;
                handled.sum += value;
            },
            {.name = "object",
             .priority = TASK_PRIORITY + 1,
             .stack = objectStack,
             .core = tskNO_AFFINITY});

        interruptPostsNb = 0;
        interruptAcceptedNb = 0;
        SetTickCall(0, &PostInInterrupt);
        SetTickCall(1, &PostInInterrupt);
        isInterruptPosting = true;
        std::array<std::uint32_t, 2> acceptedNb{};
        std::array<std::uint64_t, 2> acceptedSum{};
        RunInTasks(2, [&](int index) {
            for (std::uint32_t value = 1; value <= postsNb; ++value)
            {
                if (fixedObject.postEvent(value))
                {
                    ++acceptedNb.at(index);
                    acceptedSum.at(index) += value;
                }
                if (value % PAUSE_EVERY == 0)
                {
                    vTaskDelay(1);
                }
            }
        });
        isInterruptPosting = false;
        SetTickCall(0, nullptr);
        SetTickCall(1, nullptr);
        SleepTicks(2);
        fixedObject.stop();

        const std::uint32_t accepted = acceptedNb[0] + acceptedNb[1] + interruptAcceptedNb;
        const std::uint64_t sum = acceptedSum[0] + acceptedSum[1] +
                                  (std::uint64_t{interruptAcceptedNb} * INTERRUPT_VALUE);
        const std::uint32_t refused = (2 * postsNb) + interruptPostsNb - accepted;
        Report("active_object_from_cores_and_interrupts",
               handled.count == accepted && handled.sum == sum &&
                   fixedObject.refusedCount() == refused && interruptAcceptedNb > 0,
               std::format("{} handled of {} accepted, {} refused, {} from interrupts",
                           handled.count,
                           accepted,
                           fixedObject.refusedCount(),
                           interruptAcceptedNb.load()));
    }

    void CheckHeapActiveObject()
    {
        constexpr int postsNb = 2000;
        // A message that allocates: ESP-IDF has a heap. Posted from tasks, never from an interrupt
        ao::HeapActiveObject<std::string> object;
        std::size_t length = 0;
        object.start([&length](const std::string &text) { length += text.size(); },
                     {.name = "heap", .priority = TASK_PRIORITY + 1, .stack = heapStack});
        std::atomic<int> refusedNb = 0;
        RunInTasks(2, [&](int index) {
            for (int count = 0; count < postsNb; ++count)
            {
                if (!object.postEvent(std::string(LENGTHS.at(index), 'x')))
                {
                    ++refusedNb;
                }
            }
        });
        object.stop();
        Report("heap_active_object",
               length == postsNb * (LENGTHS[0] + LENGTHS[1]) && refusedNb == 0,
               std::format("{} characters, {} refused", length, refusedNb.load()));
    }

    void CheckStream()
    {
        constexpr std::uint32_t emitsNb = 10000;
        stream::Stream<std::uint32_t> values;
        std::uint64_t sum = 0;
        std::uint32_t count = 0;
        {
            const stream::StreamSubscription<std::uint32_t> subscription =
                values.subscribe([&sum](const std::uint32_t &value) { sum += value; });
            const stream::StreamSubscription<std::uint32_t> counter =
                values.subscribe([&count](const std::uint32_t & /*value*/) { ++count; });
            RunInTasks(2, [&values](int index) {
                for (std::uint32_t value = 1; value <= emitsNb; ++value)
                {
                    values.emit(index == 0 ? value : 2 * value);
                }
            });
        }
        values.emit(1);
        const std::uint64_t expected = 3ULL * emitsNb * (emitsNb + 1) / 2;
        Report("stream_from_both_cores",
               count == 2 * emitsNb && sum == expected,
               std::format("{} calls, sum {} of {}", count, sum, expected));
    }

    /** @brief A timer of the check below, with what its callback compares */
    struct CheckedTimer
    {
        /** @brief The earliest time of the next call */
        std::atomic<std::int64_t> earliest = 0;

        /** @brief Added to earliest at each call, zero for a single call */
        std::atomic<std::int64_t> period = 0;

        std::atomic<std::uint32_t> callsNb = 0;
        std::atomic<std::uint32_t> earlyNb = 0;
        std::atomic<std::int64_t> mostLate = 0;

        void onCall()
        {
            const std::int64_t now = Clock::now().time_since_epoch().count();
            const std::int64_t late = now - earliest.load();
            if (late < 0)
            {
                ++earlyNb;
            }
            if (late > mostLate)
            {
                mostLate = late;
            }
            // A pass late by a period drops deadlines: the next one is later still
            earliest += period;
            ++callsNb;
        }
    };

    void CheckTimers()
    {
        constexpr int timersNb = 4;
        constexpr int startsNb = 25;
        static constexpr std::array<Clock::duration, 5> DELAYS{1ms, 3ms, 9999us, 10ms, 15ms};

        timer::TimerManager manager;
        manager.start({.name = "timers", .priority = TASK_PRIORITY + 2, .stack = timersStack});

        std::array<CheckedTimer, 2 * timersNb> checked{};
        std::array<std::optional<timer::Timer>, 2 * timersNb> timers;
        for (std::size_t index = 0; index < timers.size(); ++index)
        {
            CheckedTimer *target = &checked.at(index);
            timers.at(index).emplace(manager, [target](timer::Timer::StartId /*start*/) {
                target->onCall();
            });
        }

        // Each core starts its own timers once at a time, and waits for each call
        std::array<int, 2> lostNb{};
        RunInTasks(2, [&](int index) {
            for (int start = 0; start < startsNb; ++start)
            {
                for (int number = 0; number < timersNb; ++number)
                {
                    const std::size_t slot = (index * timersNb) + number;
                    CheckedTimer &target = checked.at(slot);
                    const Clock::duration delay = DELAYS.at((start + number) % DELAYS.size());
                    const std::uint32_t before = target.callsNb;
                    target.earliest = (Clock::now() + delay).time_since_epoch().count();
                    timers.at(slot)->startOnce(delay);
                    const Clock::time_point limit = Clock::now() + delay + 100ms;
                    while (target.callsNb == before && Clock::now() < limit)
                    {
                        vTaskDelay(1);
                    }
                    if (target.callsNb == before)
                    {
                        ++lostNb.at(index);
                    }
                }
            }
        });

        // A periodic timer started on one core, stopped and destroyed on the other
        CheckedTimer &periodic = checked.at(0);
        const std::uint32_t periodicBefore = periodic.callsNb;
        std::uint32_t callsAtDestruction = 0;
        RunInTasks(2, [&](int index) {
            if (index == 0)
            {
                periodic.period = std::chrono::microseconds(2ms).count();
                periodic.earliest = (Clock::now() + 2ms).time_since_epoch().count();
                timers.at(0)->startPeriodic(2ms);
            }
            else
            {
                vTaskDelay(pdMS_TO_TICKS(60));
                timers.at(0)->stop();
                timers.at(0).reset();
                callsAtDestruction = periodic.callsNb;
            }
        });
        vTaskDelay(pdMS_TO_TICKS(60));
        const std::uint32_t callsAfter = periodic.callsNb;

        for (std::optional<timer::Timer> &checkedTimer : timers)
        {
            checkedTimer.reset();
        }
        manager.stop();

        std::uint32_t earlyNb = 0;
        std::int64_t mostLate = 0;
        for (const CheckedTimer &target : checked)
        {
            earlyNb += target.earlyNb;
            mostLate = std::max(mostLate, target.mostLate.load());
        }
        Report("timers_from_both_cores",
               earlyNb == 0 && lostNb[0] == 0 && lostNb[1] == 0 &&
                   callsAtDestruction > periodicBefore && callsAfter == callsAtDestruction,
               std::format("early {}, lost {} {}, latest {} us, periodic calls {}, {} after its "
                           "destruction",
                           earlyNb,
                           lostNb[0],
                           lostNb[1],
                           mostLate,
                           callsAtDestruction - periodicBefore,
                           callsAfter - callsAtDestruction));
    }

} // namespace

void CheckLibs()
{
    CheckActiveObject();
    CheckHeapActiveObject();
    CheckStream();
    CheckTimers();
}

} // namespace act::espidf_tests
