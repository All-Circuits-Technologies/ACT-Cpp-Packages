// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/critical_section.hpp"

#include "kernel_state.hpp"

#include "FreeRTOS.h"
#include "task.h"

namespace act::os
{
namespace
{

    /**
     * @brief Tell if a task runs, for which the kernel counts the nested critical sections
     *
     * The others save the mask and put it back. In an interrupt, the kernel imposes it. Before the
     * scheduler starts, taskEXIT_CRITICAL() would leave the interrupts masked.
     */
    bool IsInTask()
    {
        return xPortIsInsideInterrupt() == pdFALSE && IsSchedulerStarted();
    }

    /** @brief The sections held by the running task */
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): only it touches them
    constinit UBaseType_t SECTIONS_IN_TASK_NB = 0;

} // namespace

bool IsSectionHeldByTask()
{
    return SECTIONS_IN_TASK_NB != 0;
}

void CriticalSection::lock()
{
    UBaseType_t mask = 0;
    if (IsInTask())
    {
        taskENTER_CRITICAL();
        ++SECTIONS_IN_TASK_NB;
    }
    else
    {
        // The mask does not stop an interrupt more urgent than it. Before the scheduler starts, the
        // kernel does not know the limit yet
        if (IsSchedulerStarted())
        {
            portASSERT_IF_INTERRUPT_PRIORITY_INVALID();
        }
        mask = taskENTER_CRITICAL_FROM_ISR();
    }

    configASSERT(!m_native.isHeld);
    m_native.isHeld = true;
    m_native.savedMask = mask;
}

void CriticalSection::unlock()
{
    configASSERT(m_native.isHeld);
    m_native.isHeld = false;
    [[maybe_unused]] const UBaseType_t mask = m_native.savedMask;

    if (IsInTask())
    {
        --SECTIONS_IN_TASK_NB;
        taskEXIT_CRITICAL();
    }
    else
    {
        taskEXIT_CRITICAL_FROM_ISR(mask);
    }
}

} // namespace act::os
