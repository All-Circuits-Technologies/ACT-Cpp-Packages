// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes.cpp
 * @brief Makes the mistake given as argument in a task, which must stop the program on an assertion
 */

#include "act_os/assert.hpp"
#include "act_os/critical_section.hpp"
#include "act_os/mutex.hpp"
#include "act_os/notification.hpp"
#include "act_os/recursive_mutex.hpp"
#include "act_os/thread.hpp"

#include "fake_interrupt.hpp"
#include "test_threads.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <csignal>
#include <cstdlib>
#include <span>
#include <string_view>

namespace
{

using act::os::CriticalSection;
using act::os::Mutex;
using act::os::Notification;
using act::os::RecursiveMutex;
using act::os::TestConfig;
using act::os::Thread;
using act::os::ThreadConfig;

/** @brief A mistake, and the name that CTest gives to it */
struct Mistake
{
    std::string_view name;
    void (*make)();
};

constexpr std::array MISTAKES{
    Mistake{.name = "assert_fails",
            .make =
                []() {
                    const bool isWrong = false;
                    ACT_OS_ASSERT(isWrong && "an assertion of the port");
                }},
    Mistake{.name = "double_lock",
            .make =
                []() {
                    Mutex mutex;
                    mutex.lock();
                    mutex.lock();
                }},
    Mistake{.name = "double_unlock",
            .make =
                []() {
                    Mutex mutex;
                    mutex.lock();
                    mutex.unlock();
                    mutex.unlock();
                }},
    Mistake{.name = "unlock_never_locked",
            .make =
                []() {
                    Mutex mutex;
                    mutex.unlock();
                }},
    Mistake{.name = "recursive_unlock_too_many",
            .make =
                []() {
                    RecursiveMutex mutex;
                    mutex.lock();
                    mutex.unlock();
                    mutex.unlock();
                }},
    Mistake{.name = "recursive_unlock_never_locked",
            .make =
                []() {
                    RecursiveMutex mutex;
                    mutex.unlock();
                }},
    Mistake{.name = "recursive_unlock_by_another",
            .make =
                []() {
                    RecursiveMutex mutex;
                    act::os::RunInThreads(1, [&mutex]() { mutex.lock(); });
                    mutex.unlock();
                }},
    Mistake{.name = "critical_section_twice",
            .make =
                []() {
                    CriticalSection section;
                    section.lock();
                    section.lock();
                }},
    Mistake{.name = "critical_section_unlock_never_locked",
            .make =
                []() {
                    CriticalSection section;
                    section.unlock();
                }},
    Mistake{.name = "critical_section_in_too_urgent_interrupt",
            .make =
                []() {
                    CriticalSection section;
                    isInterruptTooUrgent = 1;
                    act::os::RunAsInterrupt([&section]() { section.lock(); });
                }},
    Mistake{.name = "notification_two_wait",
            .make =
                []() {
                    Notification notification;
                    act::os::RunInThreads(2, [&notification]() { notification.wait(); });
                }},
    Mistake{.name = "notification_wait_in_interrupt",
            .make =
                []() {
                    Notification notification;
                    act::os::RunAsInterrupt([&notification]() { notification.wait(); });
                }},
    Mistake{.name = "thread_start_twice",
            .make =
                []() {
                    Thread thread;
                    thread.start(TestConfig(), []() {});
                    thread.start(TestConfig(), []() {});
                }},
    Mistake{.name = "thread_join_never_started",
            .make =
                []() {
                    Thread thread;
                    thread.join();
                }},
    Mistake{.name = "thread_join_by_two_tasks",
            .make =
                []() {
                    Notification never;
                    Thread thread;
                    thread.start(TestConfig(), [&never]() { never.wait(); });
                    act::os::RunInThreads(2, [&thread]() { thread.join(); });
                }},
    Mistake{.name = "thread_join_itself",
            .make =
                []() {
                    Thread thread;
                    thread.start(TestConfig(), [&thread]() { thread.join(); });
                    thread.join();
                }},
    Mistake{.name = "thread_start_in_interrupt",
            .make =
                []() {
                    Thread thread;
                    act::os::RunAsInterrupt([&thread]() { thread.start(TestConfig(), []() {}); });
                }},
    Mistake{
        .name = "thread_stack_too_small",
        .make =
            []() {
                static act::os::ThreadStack<(configMINIMAL_STACK_SIZE - 1) * sizeof(StackType_t)>
                    STACK;
                Thread thread;
                thread.start({.priority = 1, .stack = STACK}, []() {});
            }},
    Mistake{.name = "thread_priority_of_idle",
            .make =
                []() {
                    ThreadConfig config = TestConfig();
                    config.priority = tskIDLE_PRIORITY;
                    Thread thread;
                    thread.start(config, []() {});
                }},
    Mistake{.name = "thread_priority_too_high",
            .make =
                []() {
                    ThreadConfig config = TestConfig();
                    config.priority = configMAX_PRIORITIES;
                    Thread thread;
                    thread.start(config, []() {});
                }},
};

/** @brief The mistakes made before the scheduler starts */
constexpr std::array EARLY_MISTAKES{
    Mistake{.name = "notification_wait_before_the_scheduler",
            .make =
                []() {
                    Notification notification;
                    notification.wait();
                }},
    Mistake{.name = "thread_join_before_the_scheduler",
            .make =
                []() {
                    Thread thread;
                    thread.start(TestConfig(), []() {});
                    thread.join();
                }},
};

/** @brief Make the mistake of a name, if the list has it */
void Make(std::span<const Mistake> mistakes, std::string_view name)
{
    for (const Mistake &mistake : mistakes)
    {
        if (mistake.name == name)
        {
            mistake.make();
        }
    }
}

void RunTask(void *name)
{
    Make(MISTAKES, static_cast<const char *>(name));
    vTaskEndScheduler();
}

} // namespace

int main(int argc, char **argv)
{
    const std::span args(argv, argc);
    if (args.size() != 2)
    {
        return EXIT_FAILURE;
    }

    // CTest takes a program killed by a signal for a failure, whatever it printed
    static_cast<void>(std::signal(SIGABRT, [](int /*signal*/) { std::_Exit(EXIT_FAILURE); }));

    Make(EARLY_MISTAKES, args.back());

    static StaticTask_t CONTROL;
    static std::array<StackType_t, configMINIMAL_STACK_SIZE> STACK;
    xTaskCreateStatic(&RunTask, "mistake", STACK.size(), args.back(), 1, STACK.data(), &CONTROL);
    vTaskStartScheduler();

    return 0;
}
