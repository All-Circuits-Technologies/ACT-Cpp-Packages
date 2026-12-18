// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/notification.hpp"

#include "act_os_port/native_notification.hpp"
#include "kernel_state.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <mutex>

static_assert(configTASK_NOTIFICATION_ARRAY_ENTRIES >= 2,
              "act_os needs configTASK_NOTIFICATION_ARRAY_ENTRIES set to 2 or more in "
              "FreeRTOSConfig.h: it keeps the last notification of each task");

namespace act::os
{
namespace
{

    /** @brief The notification of the tasks kept for this library: the last one, never number 0 */
    constexpr UBaseType_t INDEX = configTASK_NOTIFICATION_ARRAY_ENTRIES - 1;

    /** @brief Set the flag, and get the task to wake, null if none waits */
    TaskHandle_t SetPending(NativeNotification &native)
    {
        const std::lock_guard lock(native.section);
        native.isPending = true;
        return native.waiter;
    }

} // namespace

// The task is always woken once the critical section is given back: some ports of the kernel switch
// to it at once, and it takes the section
void Notification::notify()
{
    if (xPortIsInsideInterrupt() != pdFALSE)
    {
        if (TaskHandle_t waiter = SetPending(m_native); waiter != nullptr)
        {
            BaseType_t isSwitchNeeded = pdFALSE;
            vTaskNotifyGiveIndexedFromISR(waiter, INDEX, &isSwitchNeeded);
            // NOLINTNEXTLINE(hicpp-no-assembler): a macro of the kernel
            portYIELD_FROM_ISR(isSwitchNeeded);
        }
        return;
    }

    if (!IsSchedulerStarted())
    {
        SetPending(m_native);
        return;
    }

    // Otherwise the task could see the flag, end and be deleted before it is woken
    vTaskSuspendAll();
    if (TaskHandle_t waiter = SetPending(m_native); waiter != nullptr)
    {
        xTaskNotifyGiveIndexed(waiter, INDEX);
    }
    xTaskResumeAll();
}

void Notification::wait()
{
    configASSERT(xPortIsInsideInterrupt() == pdFALSE);
    configASSERT(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING);

    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    while (true)
    {
        {
            const std::lock_guard lock(m_native.section);
            configASSERT(m_native.waiter == nullptr || m_native.waiter == self);
            if (m_native.isPending)
            {
                m_native.isPending = false;
                m_native.waiter = nullptr;
                return;
            }
            m_native.waiter = self;
        }
        // It may also return for nothing: the kernel keeps what came after the last look
        ulTaskNotifyTakeIndexed(INDEX, pdTRUE, portMAX_DELAY);
    }
}

} // namespace act::os
