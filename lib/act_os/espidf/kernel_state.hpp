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
#include "act_os_port/thread_config.hpp"

#include <chrono>
#include <cstdint>
#include <span>

static_assert(configTASK_NOTIFICATION_ARRAY_ENTRIES >= 2,
              "act_os needs CONFIG_FREERTOS_TASK_NOTIFICATION_ARRAY_ENTRIES set to 2 or more in "
              "sdkconfig: it keeps the last notification of each task");

static_assert(sizeof(StackType_t) == 1, "the stack of a task of ESP-IDF is counted in bytes");

namespace act::os
{

/**
 * @brief The duration of a tick
 *
 * Rounded down when configTICK_RATE_HZ does not divide 1000000: a wait then counts a tick more,
 * never less.
 */
inline constexpr std::chrono::microseconds TICK =
    std::chrono::microseconds(std::chrono::seconds(1)) / configTICK_RATE_HZ;

/**
 * @brief Tell if the kernel can be used
 *
 * Before, a mutex has nothing to protect: the other core does not run tasks yet.
 */
inline bool IsSchedulerStarted()
{
    return xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED;
}

/** @brief Tell if the caller runs in an interrupt */
inline bool IsInInterrupt()
{
    return xPortInIsrContext() != pdFALSE;
}

/**
 * @brief Check that the caller may take a mutex: not in an interrupt, nor in a CriticalSection
 *
 * A core that holds a critical section, of this library or of ESP-IDF, has its interrupts masked
 * and cannot yield. Checked once the scheduler runs: a mutex does nothing before.
 */
inline void AssertMutexAllowed()
{
    configASSERT(xPortInIsrContext() == pdFALSE);
    configASSERT(!IsSchedulerStarted() || xPortCanYield());
}

/**
 * @brief Enter the section of this port, for a few instructions
 *
 * One spinlock for every caller, which keeps out the other core too. See SuspendTaskSwitch() for
 * the calls to the kernel made in it.
 */
void EnterKernelSection();

/** @brief Leave the section of EnterKernelSection() */
void ExitKernelSection();

/**
 * @brief Keep the other tasks of this core from running, for a few calls to the kernel
 *
 * In the section of the kernel rather than with vTaskSuspendAll(): a task of higher priority woken
 * on this core while the scheduler is suspended would wait for the next switch of the core, which
 * may never come. In the section, the kernel switches to it once the section is left.
 *
 * ESP-IDF documents no call to FreeRTOS in a critical section. The calls made in it here, a give
 * of a notification and the creation of a static mutex, neither wait nor allocate, and the switch
 * that a give asks for is an interrupt of the core, taken when the section is left: the kernel
 * itself asks for it with its own spinlock held. To check again with each version of ESP-IDF.
 */
inline void SuspendTaskSwitch()
{
    EnterKernelSection();
}

/** @brief Let the tasks of SuspendTaskSwitch() run again, switching to one woken meanwhile */
inline void ResumeTaskSwitch()
{
    ExitKernelSection();
}

/**
 * @brief Create the static task of a thread, on its core
 *
 * The priority and the stack are checked by the caller.
 */
inline void CreateTask(TaskFunction_t run,
                       void *parameter,
                       const ThreadConfig &config,
                       StaticTask_t &control)
{
    configASSERT(config.core == tskNO_AFFINITY ||
                 (config.core >= 0 && config.core < configNUMBER_OF_CORES));

    // The depth of ESP-IDF is in bytes, which is the size of a StackType_t
    const std::span<StackType_t> stack = config.stack.words();
    xTaskCreateStaticPinnedToCore(run,
                                  config.name,
                                  static_cast<std::uint32_t>(stack.size()),
                                  parameter,
                                  config.priority.value(),
                                  stack.data(),
                                  &control,
                                  config.core);
}

/**
 * @brief Wait until a task that suspends itself runs no more, so that its deletion is immediate
 *
 * The kernel would only free a task deleted while it runs on the other core in its idle task: the
 * memory of the task could not be used again at once. Suspended first, the task is never scheduled
 * again, even if it was only ready: the kernel switches the other core away from it, and the wait
 * lasts until it has. A task suspended on the core of the caller does not run already, whatever
 * its priority.
 */
inline void WaitUntilNotRunning(TaskHandle_t task)
{
    vTaskSuspend(task);
    while (eTaskGetState(task) == eRunning)
    {
    }
}

} // namespace act::os
