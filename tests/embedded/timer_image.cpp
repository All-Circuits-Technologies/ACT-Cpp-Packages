// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file timer_image.cpp
 * @brief The image of embedded_base.cpp, whose task also uses a manager and two timers
 *
 * What both have must stay the same: their difference is the size of act_timer, with the stack of
 * the thread of the manager.
 */

#include "act_os/mutex.hpp"
#include "act_os/thread.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <mutex>

namespace
{

using namespace std::chrono_literals;

constexpr UBaseType_t TaskPriority = 1;
constexpr std::size_t STACK_BYTES = 512;

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): all the memory is static
act::os::Mutex mutex;

/** @brief Volatile, so that the compiler keeps what the mutex protects */
volatile int counter = 0;

act::timer::TimerManager manager;
act::timer::Timer single(manager, [](act::timer::Timer::StartId start) {
    counter = counter + static_cast<int>(start);
});
act::timer::Timer periodic(manager, [](act::timer::Timer::StartId start) {
    if (periodic.isCurrent(start))
    {
        counter = counter + static_cast<int>(periodic.missedPeriods());
    }
});
act::os::ThreadStack<STACK_BYTES> managerStack;

std::array<StackType_t, configMINIMAL_STACK_SIZE> stack;
StaticTask_t task;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void UseTimers()
{
    manager.start({.name = "timers", .priority = 2, .stack = managerStack});

    single.startOnce(10ms);
    periodic.startPeriodic(5ms, act::timer::Timer::First::NOW);
    counter = counter + static_cast<int>(manager.now().time_since_epoch().count());
    vTaskDelay(1);
    single.stop();

    // The next turn starts it again
    manager.stop();
}

[[noreturn]] void Run(void * /*parameters*/)
{
    while (true)
    {
        {
            const std::lock_guard lock(mutex);
            counter = counter + 1;
        }
        if (const std::unique_lock lock(mutex, std::try_to_lock); lock.owns_lock())
        {
            counter = counter + 1;
        }
        UseTimers();
        vTaskDelay(1);
    }
}

} // namespace

int main()
{
    xTaskCreateStatic(Run, "task", stack.size(), nullptr, TaskPriority, stack.data(), &task);
    vTaskStartScheduler();
}
