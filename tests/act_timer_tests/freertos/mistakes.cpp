// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes.cpp
 * @brief The mistakes of the callers of act_timer
 */

#include "act_os/critical_section.hpp"
#include "act_os/notification.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "fake_interrupt.hpp"
#include "mistake.hpp"
#include "test_threads.hpp"

#include <array>
#include <mutex>
#include <optional>
#include <span>
#include <utility>

namespace
{

using namespace std::chrono_literals;

using act::os::Mistake;
using act::os::TestConfig;
using act::timer::Timer;
using act::timer::TimerManager;

constexpr std::array MISTAKES{
    Mistake{.name = "timer_start_in_interrupt",
            .make =
                []() {
                    TimerManager manager;
                    Timer timer(manager, [](Timer::StartId) {});
                    act::os::RunAsInterrupt([&timer]() { timer.startOnce(10ms); });
                }},
    Mistake{.name = "timer_stop_in_critical_section",
            .make =
                []() {
                    TimerManager manager;
                    Timer timer(manager, [](Timer::StartId) {});
                    act::os::CriticalSection section;
                    const std::lock_guard lock(section);
                    timer.stop();
                }},
    Mistake{.name = "delay_under_1ms",
            .make =
                []() {
                    TimerManager manager;
                    Timer timer(manager, [](Timer::StartId) {});
                    timer.startOnce(1ms - 1us);
                }},
    Mistake{.name = "delay_over_100_years",
            .make =
                []() {
                    TimerManager manager;
                    Timer timer(manager, [](Timer::StartId) {});
                    timer.startPeriodic(Timer::MAX_DELAY + 1us);
                }},
    Mistake{.name = "timer_destroyed_in_its_callback",
            .make =
                []() {
                    act::os::Notification never;
                    TimerManager manager;
                    std::optional<Timer> timer;
                    timer.emplace(manager, [&timer](Timer::StartId) { timer.reset(); });
                    manager.start(TestConfig());
                    timer->startOnce(1ms);
                    never.wait();
                }},
    Mistake{.name = "manager_start_in_interrupt",
            .make =
                []() {
                    TimerManager manager;
                    act::os::RunAsInterrupt([&manager]() { manager.start(TestConfig()); });
                }},
    Mistake{.name = "manager_start_twice",
            .make =
                []() {
                    TimerManager manager;
                    manager.start(TestConfig());
                    manager.start(TestConfig(1));
                }},
    Mistake{.name = "manager_stop_from_a_callback",
            .make =
                []() {
                    act::os::Notification never;
                    TimerManager manager;
                    Timer timer(manager, [&manager](Timer::StartId) { manager.stop(); });
                    manager.start(TestConfig());
                    timer.startOnce(1ms);
                    never.wait();
                }},
    Mistake{.name = "manager_destroyed_before_its_timer",
            .make =
                []() {
                    std::optional<TimerManager> manager(std::in_place);
                    const Timer timer(*manager, [](Timer::StartId) {});
                    manager.reset();
                }},
};

} // namespace

std::span<const Mistake> act::os::Mistakes()
{
    return MISTAKES;
}

std::span<const Mistake> act::os::EarlyMistakes()
{
    return {};
}
