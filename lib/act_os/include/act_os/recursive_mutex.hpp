// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/native_recursive_mutex.hpp"

namespace act::os
{

/**
 * @brief Mutex that the thread which holds it can take again
 *
 * It is free once its holder has given it back as many times as it took it. As Mutex, it is used
 * through std::lock_guard, and it can be a global, even one used before main.
 *
 * @note Prefer Mutex, unless the same thread must take it again.
 *
 * @warning These are mistakes of the caller, which a port may not detect: giving it back without
 *          holding it, taking it in an interrupt, destroying it while a thread holds it.
 */
class RecursiveMutex
{
    /* ## Constructors */
  public:
    /** @brief Create a free mutex */
    constexpr RecursiveMutex() = default;

    RecursiveMutex(const RecursiveMutex &) = delete;
    RecursiveMutex &operator=(const RecursiveMutex &) = delete;

    ~RecursiveMutex() = default;

    /* ## Methods */
  public:
    /** @brief Take the mutex, and wait as long as another thread has it */
    void lock();

    /** @brief Give the mutex back once, from the thread that took it */
    void unlock();

    /* ## Data members */
  private:
    /** @brief Recursive mutex of the OS, whose type is given by the port */
    NativeRecursiveMutex m_native;
};

} // namespace act::os
