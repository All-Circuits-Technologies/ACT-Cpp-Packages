// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/mutex.hpp"

#include "act_os_port/native_mutex.hpp"
#include "kernel_mutex.hpp"
#include "kernel_state.hpp"

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

namespace act::os
{
namespace
{

    /** @brief Get the mutex of the kernel to take it, which its holder must not do again */
    SemaphoreHandle_t GetHandleToTake(NativeMutex &native)
    {
        const SemaphoreHandle_t handle = GetHandle(native, [](StaticSemaphore_t *storage) {
            return xSemaphoreCreateMutexStatic(storage);
        });
        configASSERT(xSemaphoreGetMutexHolder(handle) != xTaskGetCurrentTaskHandle());
        return handle;
    }

} // namespace

NativeMutex::~NativeMutex()
{
    if (handle != nullptr)
    {
        vSemaphoreDelete(handle);
    }
}

void Mutex::lock()
{
    AssertMutexAllowed();
    if (!IsSchedulerStarted())
    {
        return;
    }

    const SemaphoreHandle_t handle = GetHandleToTake(m_native);
    // portMAX_DELAY is a finite wait if the configuration does not include vTaskSuspend
    while (xSemaphoreTake(handle, portMAX_DELAY) != pdTRUE)
    {
    }
}

bool Mutex::try_lock()
{
    AssertMutexAllowed();
    return !IsSchedulerStarted() || xSemaphoreTake(GetHandleToTake(m_native), 0) == pdTRUE;
}

// NOLINTNEXTLINE(readability-make-member-function-const): declared once for every port
void Mutex::unlock()
{
    if (!IsSchedulerStarted())
    {
        return;
    }

    // Without a handle, the mutex was never taken
    [[maybe_unused]] const bool isGiven =
        m_native.handle != nullptr && xSemaphoreGive(m_native.handle) == pdTRUE;
    configASSERT(isGiven);
}

} // namespace act::os
