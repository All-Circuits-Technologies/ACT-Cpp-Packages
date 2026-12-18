// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/native_mutex.hpp"

namespace act::os
{

/**
 * @brief Mutex of the OS the project runs on
 *
 * Its methods have the names of those of std::mutex, so it is used through std::lock_guard rather
 * than by hand. It can be a global, even one used before main.
 *
 * @note std::unique_lock works too, but on a microcontroller it can bring in std::system_error,
 *       with several kilobytes and the heap functions.
 *
 * @warning These are mistakes of the caller, which a port may not detect: taking it twice in the
 *          same thread, giving it back without holding it, taking it in an interrupt, destroying it
 *          while a thread holds it.
 */
class Mutex
{
    /* ## Constructors */
  public:
    /** @brief Create a free mutex */
    constexpr Mutex() = default;

    Mutex(const Mutex &) = delete;
    Mutex &operator=(const Mutex &) = delete;

    ~Mutex() = default;

    /* ## Methods */
  public:
    /** @brief Take the mutex, and wait as long as another thread has it */
    void lock();

    /**
     * @brief Take the mutex if it is free, without waiting
     * @return true if the mutex is taken, false if another thread has it
     */
    // NOLINTNEXTLINE(readability-identifier-naming): name imposed by the standard (Lockable)
    [[nodiscard]] bool try_lock();

    /** @brief Give the mutex back, from the thread that took it */
    void unlock();

    /* ## Data members */
  private:
    /** @brief Mutex of the OS, whose type is given by the port */
    NativeMutex m_native;
};

} // namespace act::os
