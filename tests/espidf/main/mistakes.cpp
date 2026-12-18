// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes.cpp
 * @brief The mistakes of a caller that act_os_espidf turns into an assertion, one per boot
 *
 * The assertion is recorded in the memory that a reboot leaves, before the panic that reboots.
 */

#include "act_os/assert.hpp"
#include "act_os/critical_section.hpp"
#include "act_os/mutex.hpp"
#include "act_os/notification.hpp"
#include "act_os/recursive_mutex.hpp"
#include "act_os/thread.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "checks.hpp"
#include "harness.hpp"

#include "esp_attr.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <mutex>
#include <string_view>

extern "C"
{
    // NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp): names of the linker
    // NOLINTBEGIN(readability-identifier-naming): same
    [[noreturn]] void __real___assert_func(const char *file,
                                           int line,
                                           const char *function,
                                           const char *expression);
    [[noreturn]] void __wrap___assert_func(const char *file,
                                           int line,
                                           const char *function,
                                           const char *expression);
    // NOLINTEND(readability-identifier-naming)
    // NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
}

namespace act::espidf_tests
{
namespace
{

    using namespace std::chrono_literals;

    constexpr std::uint32_t MAGIC = 0xAC7E5D1FU;

    /** @brief The ends of the texts of an assertion that are kept */
    constexpr std::size_t FILE_SIZE = 64;
    constexpr std::size_t EXPRESSION_SIZE = 128;

    /** @brief The stack of a task of a mistake, in bytes */
    constexpr std::uint32_t TASK_STACK_BYTES = 2048;

    /** @brief A stack below configMINIMAL_STACK_SIZE */
    constexpr std::size_t TOO_SMALL_BYTES = 256;

    /** @brief The ticks to wait for an assertion in another task, or at a tick */
    constexpr TickType_t ASSERT_TICKS = 10;

    /** @brief What a boot that continues the run goes on with */
    enum class Phase : std::uint32_t
    {
        CHECKS = 1,
        MISTAKES = 2,
    };

    /** @brief What the boots share */
    struct State
    {
        std::uint32_t magic;
        Phase phase;
        std::uint32_t next;
        std::uint32_t passedNb;
        std::uint32_t failedNb;

        /** @brief Whether the next boot makes the mistake, before the scheduler starts */
        std::uint32_t isArmed;

        std::uint32_t isAsserted;
        int line;
        std::array<char, FILE_SIZE> file;
        std::array<char, EXPRESSION_SIZE> expression;
    };

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): kept by a reboot
    RTC_NOINIT_ATTR State state;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    /** @brief Copy a text of the assertion, its end if it is too long */
    template <std::size_t SIZE>
    void Keep(std::array<char, SIZE> &kept, const char *text)
    {
        const std::string_view view = text != nullptr ? text : "";
        const std::string_view end =
            view.size() < SIZE ? view : view.substr(view.size() - SIZE + 1);
        std::memcpy(kept.data(), end.data(), end.size());
        kept.at(end.size()) = '\0';
    }

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): the objects of the mistakes
    os::CriticalSection section;
    os::Mutex mutexOfInterrupt;
    os::Mutex lockedEarly;
    os::Notification notification;
    os::Thread thread;
    os::ThreadStack<STACK_BYTES> threadStack;
    os::ThreadStack<TOO_SMALL_BYTES> smallStack;
    std::atomic<bool> isHeld = false;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    /** @brief A mistake, with where it must assert */
    struct Mistake
    {
        std::string_view name;
        void (*make)();

        /** @brief The end of the name of the file of the assertion */
        std::string_view file;

        /** @brief A part of the condition */
        std::string_view text;

        /** @brief Made instead of make, by a global constructor, before the scheduler starts */
        void (*early)() = nullptr;
    };

    void Hold(void * /*parameter*/)
    {
        section.lock();
        isHeld = true;
        while (true)
        {
        }
    }

    void WaitForever(void * /*parameter*/)
    {
        notification.wait();
        vTaskDelete(nullptr);
    }

    void JoinThread(void * /*parameter*/)
    {
        thread.join();
        vTaskDelete(nullptr);
    }

    void StartThread(BaseType_t core, os::ThreadStackRef stack)
    {
        thread.start({.name = "mistake", .priority = TASK_PRIORITY, .stack = stack, .core = core},
                     []() { vTaskDelay(portMAX_DELAY); });
    }

    constexpr std::array<Mistake, 25> MISTAKES{{
        {.name = "mutex_lock_twice",
         .make =
             []() {
                 os::Mutex mutex;
                 mutex.lock();
                 mutex.lock();
             },
         .file = "mutex.cpp",
         .text = "GetMutexHolder"},
        {.name = "mutex_unlock_never_locked",
         .make =
             []() {
                 os::Mutex mutex;
                 mutex.unlock();
             },
         .file = "mutex.cpp",
         .text = "isGiven"},
        {.name = "mutex_lock_while_the_scheduler_is_suspended",
         .make =
             []() {
                 os::Mutex mutex;
                 vTaskSuspendAll();
                 mutex.lock();
             },
         .file = "queue.c",
         .text = "xTicksToWait != 0"},
        {.name = "mutex_taken_before_the_scheduler_given_back_after",
         .make = []() { lockedEarly.unlock(); },
         .file = "mutex.cpp",
         .text = "isGiven"},
        {.name = "mutex_lock_in_interrupt",
         .make =
             []() {
                 SetTickCall(1, []() { mutexOfInterrupt.lock(); });
                 SleepTicks(ASSERT_TICKS);
             },
         .file = "kernel_state.hpp",
         .text = "xPortInIsrContext"},
        {.name = "mutex_lock_in_critical_section",
         .make =
             []() {
                 os::Mutex mutex;
                 const std::lock_guard lock(section);
                 mutex.lock();
             },
         .file = "kernel_state.hpp",
         .text = "xPortCanYield"},
        {.name = "recursive_mutex_lock_in_critical_section",
         .make =
             []() {
                 os::RecursiveMutex mutex;
                 const std::lock_guard lock(section);
                 mutex.lock();
             },
         .file = "kernel_state.hpp",
         .text = "xPortCanYield"},
        {.name = "recursive_mutex_unlock_never_locked",
         .make =
             []() {
                 os::RecursiveMutex mutex;
                 mutex.unlock();
             },
         .file = "recursive_mutex.cpp",
         .text = "isGiven"},
        {.name = "critical_section_twice",
         .make =
             []() {
                 section.lock();
                 section.lock();
             },
         .file = "critical_section.cpp",
         .text = "NO_CORE"},
        {.name = "critical_section_unlock_never_locked",
         .make = []() { section.unlock(); },
         .file = "critical_section.cpp",
         .text = "xPortGetCoreID"},
        {.name = "critical_section_unlock_held_by_the_other_core",
         .make =
             []() {
                 xTaskCreatePinnedToCore(&Hold,
                                         "hold",
                                         TASK_STACK_BYTES,
                                         nullptr,
                                         TASK_PRIORITY,
                                         nullptr,
                                         1);
                 while (!isHeld)
                 {
                 }
                 section.unlock();
             },
         .file = "critical_section.cpp",
         .text = "xPortGetCoreID"},
        {.name = "notification_two_waiters",
         .make =
             []() {
                 xTaskCreatePinnedToCore(&WaitForever,
                                         "wait",
                                         TASK_STACK_BYTES,
                                         nullptr,
                                         TASK_PRIORITY,
                                         nullptr,
                                         1);
                 SleepTicks(2);
                 notification.wait();
             },
         .file = "notification.cpp",
         .text = "waiter == self"},
        {.name = "notification_wait_before_the_scheduler",
         .make = nullptr,
         .file = "notification.cpp",
         .text = "xTaskGetSchedulerState() ==",
         .early = []() { notification.wait(); }},
        {.name = "notification_wait_in_interrupt",
         .make =
             []() {
                 SetTickCall(1, []() { notification.wait(); });
                 SleepTicks(ASSERT_TICKS);
             },
         .file = "notification.cpp",
         .text = "IsInInterrupt"},
        {.name = "thread_start_twice",
         .make =
             []() {
                 StartThread(tskNO_AFFINITY, threadStack);
                 StartThread(tskNO_AFFINITY, threadStack);
             },
         .file = "thread.cpp",
         .text = "isStarted"},
        {.name = "thread_join_itself",
         .make =
             []() {
                 thread.start({.name = "mistake", .priority = TASK_PRIORITY, .stack = threadStack},
                              []() { thread.join(); });
                 SleepTicks(ASSERT_TICKS);
             },
         .file = "thread.cpp",
         .text = "isCurrent"},
        {.name = "thread_join_without_start",
         .make = []() { thread.join(); },
         .file = "thread.cpp",
         .text = "isStarted()"},
        {.name = "thread_join_from_two_tasks",
         .make =
             []() {
                 StartThread(tskNO_AFFINITY, threadStack);
                 xTaskCreatePinnedToCore(&JoinThread,
                                         "join",
                                         TASK_STACK_BYTES,
                                         nullptr,
                                         TASK_PRIORITY,
                                         nullptr,
                                         1);
                 SleepTicks(2);
                 thread.join();
             },
         .file = "thread.cpp",
         .text = "isTheOnlyJoin"},
        {.name = "thread_join_before_the_scheduler",
         .make = nullptr,
         .file = "notification.cpp",
         .text = "xTaskGetSchedulerState() ==",
         .early =
             []() {
                 StartThread(tskNO_AFFINITY, threadStack);
                 thread.join();
             }},
        {.name = "thread_start_in_interrupt",
         .make =
             []() {
                 SetTickCall(1, []() { StartThread(tskNO_AFFINITY, threadStack); });
                 SleepTicks(ASSERT_TICKS);
             },
         .file = "thread.cpp",
         .text = "IsInInterrupt"},
        {.name = "thread_priority_out_of_bounds",
         .make =
             []() {
                 thread.start(
                     {.name = "mistake", .priority = configMAX_PRIORITIES, .stack = threadStack},
                     []() {});
             },
         .file = "thread.cpp",
         .text = "priority <"},
        {.name = "thread_core_out_of_range",
         .make = []() { StartThread(configNUMBER_OF_CORES, threadStack); },
         .file = "kernel_state.hpp",
         .text = "config.core >= 0"},
        {.name = "thread_stack_too_small",
         .make = []() { StartThread(tskNO_AFFINITY, smallStack); },
         .file = "thread.cpp",
         .text = "stack.size() >="},
        {.name = "timer_delay_under_1ms",
         .make =
             []() {
                 timer::TimerManager manager;
                 timer::Timer timer(manager, [](timer::Timer::StartId /*start*/) {});
                 timer.startOnce(500us);
             },
         .file = "timer.cpp",
         .text = "1 ms at least"},
        {.name = "assert_fails",
         .make = []() { ACT_OS_ASSERT(false && "an assertion of the port"); },
         .file = "mistakes.cpp",
         .text = "an assertion of the port"},
    }};

    /**
     * @brief Make the mistake armed by the last boot, before the scheduler starts. Take a mutex
     *        too, which the scheduler then does not see as taken
     */
    struct EarlyMistake
    {
        EarlyMistake()
        {
            lockedEarly.lock();
            if (state.magic == MAGIC && state.isArmed != 0 && state.next < MISTAKES.size())
            {
                state.isArmed = 0;
                MISTAKES.at(state.next).early();
            }
        }
    };

    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): made by its constructor
    const EarlyMistake EARLY_MISTAKE;

    /** @brief Check the assertion of the last boot against its mistake */
    void CheckLast()
    {
        const Mistake &mistake = MISTAKES.at(state.next);
        const std::string_view file = state.file.data();
        const std::string_view expression = state.expression.data();
        const bool isAsserted = state.isAsserted != 0;
        Report(std::format("mistake_{}", mistake.name),
               isAsserted && file.ends_with(mistake.file) && expression.contains(mistake.text),
               isAsserted ? std::format("asserted in {}:{} ({})", file, state.line, expression)
                          : "no assertion");
        ++state.next;
    }

} // namespace

bool StartBoot()
{
    const esp_reset_reason_t reason = esp_reset_reason();
    if (state.magic != MAGIC || reason == ESP_RST_POWERON || reason == ESP_RST_EXT)
    {
        state = {.magic = MAGIC,
                 .phase = Phase::CHECKS,
                 .next = 0,
                 .passedNb = 0,
                 .failedNb = 0,
                 .isArmed = 0,
                 .isAsserted = 0,
                 .line = 0,
                 .file = {},
                 .expression = {}};
        return true;
    }

    if (state.phase == Phase::CHECKS)
    {
        Report("checks_rebooted",
               false,
               std::format("reset reason {} during the checks", static_cast<int>(reason)));
    }
    else
    {
        CheckLast();
    }
    return false;
}

void RunMistakes()
{
    state.phase = Phase::MISTAKES;
    // Report() counts the results of this boot only
    state.passedNb += PassedNb();
    state.failedNb += FailedNb();

    if (state.next < MISTAKES.size())
    {
        const Mistake &mistake = MISTAKES.at(state.next);
        state.isAsserted = 0;
        state.line = 0;
        state.file = {};
        state.expression = {};
        Print(std::format("act_os_espidf_tests: making mistake_{}", mistake.name));
        if (mistake.early != nullptr)
        {
            // Made by the next boot, before the scheduler starts
            state.isArmed = 1;
            esp_restart();
        }
        mistake.make();
        // Some assert in another task, or at a tick
        SleepTicks(pdMS_TO_TICKS(500));
        Print(std::format("act_os_espidf_tests: mistake_{} did not assert", mistake.name));
        esp_restart();
    }

    Print(std::format("act_os_espidf_tests: {} passed, {} failed", state.passedNb, state.failedNb));
    state.magic = 0;
}

} // namespace act::espidf_tests

void __wrap___assert_func(const char *file, int line, const char *function, const char *expression)
{
    using act::espidf_tests::state;
    state.isAsserted = 1;
    state.line = line;
    act::espidf_tests::Keep(state.file, file);
    act::espidf_tests::Keep(state.expression, expression);
    __real___assert_func(file, line, function, expression);
}
