// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/mutex.hpp"

#include "act_os_port/native_mutex.hpp"

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

namespace act::os
{
namespace
{

    /**
     * @brief Tell if the kernel can be used
     *
     * Before, only one flow of control runs, so there is nothing to protect. And on a Cortex-M, a
     * critical section of the kernel would leave the interrupts masked until the scheduler starts.
     */
    bool IsSchedulerStarted()
    {
        return xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED;
    }

    /** @brief Get the mutex of the kernel, created if this is its first use */
    SemaphoreHandle_t GetHandle(NativeMutex &native)
    {
        taskENTER_CRITICAL();
        if (native.handle == nullptr)
        {
            native.handle = xSemaphoreCreateMutexStatic(&native.storage);
        }
        const SemaphoreHandle_t handle = native.handle;
        taskEXIT_CRITICAL();
        return handle;
    }

    /** @brief Get the mutex of the kernel to take it, which its holder must not do again */
    SemaphoreHandle_t GetHandleToTake(NativeMutex &native)
    {
        const SemaphoreHandle_t handle = GetHandle(native);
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
