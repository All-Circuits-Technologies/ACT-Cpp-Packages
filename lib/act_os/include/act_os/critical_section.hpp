// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/native_critical_section.hpp"

namespace act::os
{

/**
 * @brief Lock of a few instructions, which an interrupt can take too where the port has them
 *
 * On a microcontroller, it masks the interrupts: what it protects is short, and does not call the
 * OS. It is used through std::lock_guard. It can be a global, even one used before main.
 *
 * @note Prefer Mutex, unless an interrupt uses what is protected.
 *
 * Another critical section can be taken inside, if it is given back first.
 *
 * @warning These are mistakes of the caller, which a port may not detect: taking it twice, giving
 * it back without holding it, waiting or calling the OS while it is held, destroying it while it is
 * held.
 */
class CriticalSection
{
    /* ## Constants */
  public:
    /**
     * @brief Whether the port has a heap that a library can use
     *
     * A critical section is never held during an allocation, even then.
     */
    static constexpr bool CAN_ALLOCATE = NativeCriticalSection::CAN_ALLOCATE;

    /* ## Constructors */
  public:
    /** @brief Create a free critical section */
    constexpr CriticalSection() = default;

    CriticalSection(const CriticalSection &) = delete;
    CriticalSection &operator=(const CriticalSection &) = delete;

    ~CriticalSection() = default;

    /* ## Methods */
  public:
    /** @brief Take it, and wait as long as another thread has it */
    void lock();

    /** @brief Give it back, from the thread or the interrupt that took it */
    void unlock();

    /* ## Data members */
  private:
    /** @brief What the port needs, whose type it gives */
    NativeCriticalSection m_native;
};

} // namespace act::os
