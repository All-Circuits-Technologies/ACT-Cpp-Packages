// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file embedded_base.cpp
 * @brief Image of the kernel with a task that takes a mutex
 */

#include "act_os/mutex.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <mutex>

namespace
{

constexpr UBaseType_t TaskPriority = 1;

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): all the memory is static
act::os::Mutex mutex;

/** @brief Volatile, so that the compiler keeps what the mutex protects */
volatile int counter = 0;

std::array<StackType_t, configMINIMAL_STACK_SIZE> stack;
StaticTask_t task;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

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
        vTaskDelay(1);
    }
}

} // namespace

int main()
{
    xTaskCreateStatic(Run, "task", stack.size(), nullptr, TaskPriority, stack.data(), &task);
    vTaskStartScheduler();
}
