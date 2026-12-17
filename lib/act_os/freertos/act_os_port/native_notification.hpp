// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/critical_section.hpp"

#include "FreeRTOS.h"
#include "task.h"

namespace act::os
{

/** @brief Flag, with the task to wake when it is set. Both are under the critical section */
struct NativeNotification
{
    CriticalSection section;

    /** @brief Whether a notification waits for a task */
    bool isPending = false;

    /** @brief The task that waits, null if none */
    TaskHandle_t waiter = nullptr;
};

} // namespace act::os
