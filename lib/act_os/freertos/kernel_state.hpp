// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file kernel_state.hpp
 * @brief What the classes of this port share. It is not for the users of the library
 */

#include "FreeRTOS.h"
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

} // namespace act::os
