// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes.cpp
 * @brief The mistakes of the callers of act_ao
 */

#include "act_ao/active_object.hpp"
#include "act_os/notification.hpp"

#include "fake_interrupt.hpp"
#include "mistake.hpp"
#include "test_threads.hpp"

#include <array>
#include <span>

namespace
{

using act::os::Mistake;
using act::os::TestConfig;

using Object = act::ao::ActiveObject<int, 4>;

constexpr std::array MISTAKES{
    Mistake{.name = "start_twice",
            .make =
                []() {
                    Object object;
                    object.start([](const int &) {}, TestConfig());
                    object.start([](const int &) {}, TestConfig(1));
                }},
    Mistake{.name = "start_in_interrupt",
            .make =
                []() {
                    Object object;
                    act::os::RunAsInterrupt(
                        [&object]() { object.start([](const int &) {}, TestConfig()); });
                }},
    Mistake{.name = "stop_by_two_tasks",
            .make =
                []() {
                    act::os::Notification never;
                    Object object;
                    object.start([&never](const int &) { never.wait(); }, TestConfig());
                    static_cast<void>(object.postEvent(1));
                    act::os::RunInThreads(2, [&object]() { object.stop(); });
                }},
    Mistake{.name = "stop_from_the_handler",
            .make =
                []() {
                    Object object;
                    object.start([&object](const int &) { object.stop(); }, TestConfig());
                    static_cast<void>(object.postEvent(1));
                    object.stop();
                }},
};

constexpr std::array EARLY_MISTAKES{
    Mistake{.name = "stop_before_the_scheduler",
            .make =
                []() {
                    Object object;
                    object.start([](const int &) {}, TestConfig());
                    object.stop();
                }},
};

} // namespace

std::span<const Mistake> act::os::Mistakes()
{
    return MISTAKES;
}

std::span<const Mistake> act::os::EarlyMistakes()
{
    return EARLY_MISTAKES;
}
