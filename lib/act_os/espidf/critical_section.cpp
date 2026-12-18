// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/critical_section.hpp"

#include "act_os_port/native_critical_section.hpp"
#include "kernel_state.hpp"

#include <atomic>

namespace act::os
{
namespace
{

    /** @brief The spinlock of EnterKernelSection(), shared by its callers */
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): see above
    constinit portMUX_TYPE KERNEL_SECTION = portMUX_INITIALIZER_UNLOCKED;

} // namespace

void EnterKernelSection()
{
    portENTER_CRITICAL_SAFE(&KERNEL_SECTION);
}

void ExitKernelSection()
{
    portEXIT_CRITICAL_SAFE(&KERNEL_SECTION);
}

// The _SAFE macros choose the call of a task or of an interrupt. Both mask the interrupts of the
// core up to the limit of the kernel, then spin until the other core gives the spinlock back.
// Before the scheduler starts too, and the interrupts are put back as they were by the last exit of
// the core
void CriticalSection::lock()
{
    portENTER_CRITICAL_SAFE(&m_native.spinlock);
    // The core that holds a spinlock of ESP-IDF takes it again at once: only this sees the mistake
    configASSERT(m_native.holder.load(std::memory_order_relaxed) == NativeCriticalSection::NO_CORE);
    m_native.holder.store(xPortGetCoreID(), std::memory_order_relaxed);
}

void CriticalSection::unlock()
{
    // Interrupts masked, the caller that holds it stays on its core
    configASSERT(m_native.holder.load(std::memory_order_relaxed) == xPortGetCoreID());
    m_native.holder.store(NativeCriticalSection::NO_CORE, std::memory_order_relaxed);
    portEXIT_CRITICAL_SAFE(&m_native.spinlock);
}

} // namespace act::os
