// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file kernel_mutex.hpp
 * @brief What the mutexes of this port share. It is not for the users of the library
 */

#include "act_os_port/native_mutex.hpp"

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

namespace act::os
{

/**
 * @brief Tell if the kernel can be used
 *
 * Before, only one flow of control runs, so there is nothing to protect. And on a Cortex-M, a
 * critical section of the kernel would leave the interrupts masked until the scheduler starts.
 */
inline bool IsSchedulerStarted()
{
    return xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED;
}

/**
 * @brief Get the mutex of the kernel, created if this is its first use
 * @param create Creates the mutex in the storage it receives
 */
template <typename TCreate>
SemaphoreHandle_t GetHandle(NativeMutex &native, const TCreate &create)
{
    taskENTER_CRITICAL();
    if (native.handle == nullptr)
    {
        native.handle = create(&native.storage);
    }
    const SemaphoreHandle_t handle = native.handle;
    taskEXIT_CRITICAL();
    return handle;
}

} // namespace act::os
