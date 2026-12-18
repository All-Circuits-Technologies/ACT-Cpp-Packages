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

#ifdef configNUMBER_OF_CORES
static_assert(configNUMBER_OF_CORES == 1,
              "act_os runs on one core: set configNUMBER_OF_CORES to 1 in FreeRTOSConfig.h");
#endif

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
 * @brief Tell if the running task holds a CriticalSection
 *
 * On one core, no other task runs while one holds it. Those taken in an interrupt or before the
 * scheduler starts are not counted.
 */
bool IsSectionHeldByTask();

/**
 * @brief Check that the caller may take a mutex: not in an interrupt, nor in a CriticalSection
 *
 * The kernel only detects the first one on some ports.
 */
inline void AssertMutexAllowed()
{
    configASSERT(xPortIsInsideInterrupt() == pdFALSE);
    configASSERT(!IsSectionHeldByTask());
}

} // namespace act::os
