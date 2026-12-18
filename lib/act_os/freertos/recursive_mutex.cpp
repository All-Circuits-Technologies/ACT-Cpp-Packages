// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/recursive_mutex.hpp"

#include "kernel_mutex.hpp"
#include "kernel_state.hpp"

#include "FreeRTOS.h"
#include "semphr.h"

static_assert(configUSE_RECURSIVE_MUTEXES == 1,
              "act_os needs configUSE_RECURSIVE_MUTEXES set to 1 in FreeRTOSConfig.h");

namespace act::os
{

void RecursiveMutex::lock()
{
    AssertMutexAllowed();
    if (!IsSchedulerStarted())
    {
        return;
    }

    const SemaphoreHandle_t handle = GetHandle(m_native, [](StaticSemaphore_t *storage) {
        return xSemaphoreCreateRecursiveMutexStatic(storage);
    });
    // portMAX_DELAY is a finite wait if the configuration does not include vTaskSuspend
    while (xSemaphoreTakeRecursive(handle, portMAX_DELAY) != pdTRUE)
    {
    }
}

// NOLINTNEXTLINE(readability-make-member-function-const): declared once for every port
void RecursiveMutex::unlock()
{
    if (!IsSchedulerStarted())
    {
        return;
    }

    // Without a handle, the mutex was never taken
    [[maybe_unused]] const bool isGiven =
        m_native.handle != nullptr && xSemaphoreGiveRecursive(m_native.handle) == pdTRUE;
    configASSERT(isGiven);
}

} // namespace act::os
