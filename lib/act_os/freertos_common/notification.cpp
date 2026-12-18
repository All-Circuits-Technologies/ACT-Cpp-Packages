// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/notification.hpp"

#include "act_os/clock.hpp"
#include "act_os_port/kernel.hpp"
#include "act_os_port/native_notification.hpp"
#include "kernel_state.hpp"
#include "tick_count.hpp"

#include <algorithm>
#include <cstdint>
#include <mutex>

namespace act::os
{
namespace
{

    /** @brief The notification of the tasks kept for this library: the last one, never number 0 */
    constexpr UBaseType_t INDEX = configTASK_NOTIFICATION_ARRAY_ENTRIES - 1;

    /**
     * @brief Take the notification if it is pending, otherwise make the calling task the one that
     *        waits
     * @param received The gives the task received since its last look
     * @param isOver Whether the deadline is reached: the task then does not wait
     * @param owed Set, when the task stops waiting, to the gives announced to it and not received
     * @return true if it is taken
     */
    bool TakeOrWait(NativeNotification &native,
                    TaskHandle_t self,
                    std::uint32_t received,
                    bool isOver,
                    std::uint32_t &owed)
    {
        const std::lock_guard lock(native.section);
        configASSERT(native.waiter == nullptr || native.waiter == self);
        native.announcedNb -= received;
        if (native.isPending || isOver)
        {
            const bool isTaken = native.isPending;
            native.isPending = false;
            native.waiter = nullptr;
            owed = native.announcedNb;
            native.announcedNb = 0;
            return isTaken;
        }
        native.waiter = self;
        return false;
    }

    /**
     * @brief Receive the gives announced to the calling task that are still on their way
     *
     * On two cores, a notifier may not have given yet when the task sees the flag. Once they are
     * received, no notifier holds the task any more: it can end, and be deleted.
     */
    void ReceiveOwed(std::uint32_t owed)
    {
        while (owed > 0)
        {
            const std::uint32_t received = ulTaskNotifyTakeIndexed(INDEX, pdTRUE, portMAX_DELAY);
            owed -= std::min(received, owed);
        }
    }

    /**
     * @brief Get the ticks of a wait, rounded up so that it does not end before the delay
     *
     * At most portMAX_DELAY - 1: portMAX_DELAY waits for ever where the kernel has vTaskSuspend.
     */
    TickType_t ToTicks(Clock::duration delay)
    {
        return ticks::DelayToTicks<TickType_t>(delay, TICK, portMAX_DELAY - 1);
    }

    /**
     * @brief Set the flag, and get the task to wake, null if none waits
     *
     * A task returned counts one give announced to it, which the caller makes at once.
     */
    TaskHandle_t SetPending(NativeNotification &native)
    {
        const std::lock_guard lock(native.section);
        native.isPending = true;
        if (native.waiter != nullptr)
        {
            ++native.announcedNb;
        }
        return native.waiter;
    }

} // namespace

// The task is always woken once the critical section is given back: some ports of the kernel switch
// to it at once, and it takes the section
void Notification::notify()
{
    if (IsInInterrupt())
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

    // No other task of this core runs between the flag and the give, which the waiter that sees the
    // flag waits for
    SuspendTaskSwitch();
    if (TaskHandle_t waiter = SetPending(m_native); waiter != nullptr)
    {
        xTaskNotifyGiveIndexed(waiter, INDEX);
    }
    ResumeTaskSwitch();
}

void Notification::wait()
{
    configASSERT(!IsInInterrupt());
    configASSERT(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING);

    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    std::uint32_t received = 0;
    std::uint32_t owed = 0;
    while (!TakeOrWait(m_native, self, received, false, owed))
    {
        // It may also return for nothing: the kernel keeps what came after the last look
        received = ulTaskNotifyTakeIndexed(INDEX, pdTRUE, portMAX_DELAY);
    }
    ReceiveOwed(owed);
}

bool Notification::waitUntil(Clock::time_point deadline)
{
    configASSERT(!IsInInterrupt());
    configASSERT(xTaskGetSchedulerState() == taskSCHEDULER_RUNNING);

    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    std::uint32_t received = 0;
    std::uint32_t owed = 0;
    while (true)
    {
        // Read before the look at the flag: a notification that comes after is not missed
        const Clock::duration left = deadline - Clock::now();
        const bool isOver = left <= Clock::duration::zero();
        const bool isTaken = TakeOrWait(m_native, self, received, isOver, owed);
        if (isTaken || isOver)
        {
            ReceiveOwed(owed);
            return isTaken;
        }
        // It may return for nothing, or before a far deadline: both are read again
        received = ulTaskNotifyTakeIndexed(INDEX, pdTRUE, ToTicks(left));
    }
}

} // namespace act::os
