// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file kernel_mutex.hpp
 * @brief What the mutexes of the ports of FreeRTOS share. It is not for the users of the library
 */

#include "act_os_port/kernel.hpp"
#include "act_os_port/native_mutex.hpp"
#include "kernel_state.hpp"

namespace act::os
{

/**
 * @brief Get the mutex of the kernel, created if this is its first use
 * @param create Creates the mutex in the storage it receives
 */
template <typename TCreate>
SemaphoreHandle_t GetHandle(NativeMutex &native, const TCreate &create)
{
    EnterKernelSection();
    if (native.handle == nullptr)
    {
        native.handle = create(&native.storage);
    }
    const SemaphoreHandle_t handle = native.handle;
    ExitKernelSection();
    return handle;
}

} // namespace act::os
