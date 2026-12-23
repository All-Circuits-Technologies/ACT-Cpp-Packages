// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file kernel_state.hpp
 * @brief What the code shared by the ports of FreeRTOS needs of this one. It is not for the users
 *        of the library
 */

#include "act_os_port/kernel.hpp"
#include "act_os_port/native_clock.hpp"
#include "act_os_port/thread_config.hpp"

#include <chrono>
#include <span>

#ifdef configNUMBER_OF_CORES
static_assert(configNUMBER_OF_CORES == 1,
              "act_os runs on one core: set configNUMBER_OF_CORES to 1 in FreeRTOSConfig.h");
#endif

static_assert(configTASK_NOTIFICATION_ARRAY_ENTRIES >= 2,
              "act_os needs configTASK_NOTIFICATION_ARRAY_ENTRIES set to 2 or more in "
              "FreeRTOSConfig.h: it keeps the last notification of each task");

static_assert(configUSE_RECURSIVE_MUTEXES == 1,
              "act_os needs configUSE_RECURSIVE_MUTEXES set to 1 in FreeRTOSConfig.h");

static_assert(INCLUDE_vTaskDelete == 1 && INCLUDE_vTaskSuspend == 1,
              "act_os needs INCLUDE_vTaskDelete and INCLUDE_vTaskSuspend set to 1 in "
              "FreeRTOSConfig.h");

namespace act::os
{

/** @brief The duration of a tick */
inline constexpr std::chrono::microseconds TICK = NativeClock::PRECISION;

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

/** @brief Tell if the caller runs in an interrupt */
inline bool IsInInterrupt()
{
    return xPortIsInsideInterrupt() != pdFALSE;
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

/**
 * @brief Enter the section of the kernel, for a few instructions of this port in a task
 *
 * The smallest cores have no atomic exchange.
 */
inline void EnterKernelSection()
{
    taskENTER_CRITICAL();
}

/** @brief Leave the section of EnterKernelSection() */
inline void ExitKernelSection()
{
    taskEXIT_CRITICAL();
}

/** @brief Keep the other tasks of this core from running, for a few calls to the kernel */
inline void SuspendTaskSwitch()
{
    vTaskSuspendAll();
}

/** @brief Let the tasks of SuspendTaskSwitch() run again, switching to one woken meanwhile */
inline void ResumeTaskSwitch()
{
    xTaskResumeAll();
}

/**
 * @brief Create the static task of a thread
 *
 * The priority and the stack are checked by the caller.
 */
inline void CreateTask(TaskFunction_t run,
                       void *parameter,
                       const ThreadConfig &config,
                       StaticTask_t &control)
{
    const std::span<StackType_t> stack = config.stack.words();
    xTaskCreateStatic(run,
                      config.name,
                      stack.size(),
                      parameter,
                      config.priority.value(),
                      stack.data(),
                      &control);
}

/**
 * @brief Wait until a task that suspends itself runs no more, so that its deletion is immediate
 *
 * Nothing to wait on one core: the caller runs.
 */
inline void WaitUntilNotRunning(TaskHandle_t /*task*/)
{
}

} // namespace act::os
