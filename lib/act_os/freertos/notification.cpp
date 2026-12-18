// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/notification.hpp"

#include "act_os/clock.hpp"
#include "act_os_port/native_notification.hpp"
#include "kernel_state.hpp"
#include "tick_count.hpp"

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

    /**
     * @brief Take the notification if it is pending, otherwise make the calling task the one that
     *        waits
     * @param isOver Whether the deadline is reached: the task then does not wait
     * @return true if it is taken
     */
    bool TakeOrWait(NativeNotification &native, TaskHandle_t self, bool isOver)
    {
        const std::lock_guard lock(native.section);
        configASSERT(native.waiter == nullptr || native.waiter == self);
        if (native.isPending || isOver)
        {
            const bool isTaken = native.isPending;
            native.isPending = false;
            native.waiter = nullptr;
            return isTaken;
        }
        native.waiter = self;
        return false;
    }

    /**
     * @brief Get the ticks of a wait, rounded up so that it does not end before the delay
     *
     * At most portMAX_DELAY - 1: portMAX_DELAY waits for ever where the kernel has vTaskSuspend.
     */
    TickType_t ToTicks(Clock::duration delay)
    {
        return ticks::DelayToTicks<TickType_t>(delay, Clock::PRECISION, portMAX_DELAY - 1);
    }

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
    while (!TakeOrWait(m_native, self, false))
    {
        // It may also return for nothing: the kernel keeps what came after the last look
        ulTaskNotifyTakeIndexed(INDEX, pdTRUE, portMAX_DELAY);
    }
}

bool Notification::waitUntil(Clock::time_point deadline)
{
    configASSERT(xPortIsInsideInterrupt() == pdFALSE);
    configASSERT(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING);

    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    while (true)
    {
        // Read before the look at the flag: a notification that comes after is not missed
        const Clock::duration left = deadline - Clock::now();
        if (TakeOrWait(m_native, self, left <= Clock::duration::zero()))
        {
            return true;
        }
        if (left <= Clock::duration::zero())
        {
            return false;
        }
        // It may return for nothing, or before a far deadline: both are read again
        ulTaskNotifyTakeIndexed(INDEX, pdTRUE, ToTicks(left));
    }
}

} // namespace act::os
