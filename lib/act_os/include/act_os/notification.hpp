// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/clock.hpp"
#include "act_os_port/native_notification.hpp"

namespace act::os
{

/**
 * @brief Wakes a thread that waits
 *
 * A notification made before the wait is not lost: the wait then returns at once. Several made
 * before a wait count as one. It can be a global, even one used before main.
 *
 * One thread at most waits at a time. It may destroy the object as soon as its wait returns, if
 * nobody else is going to notify it.
 *
 * @warning These are mistakes of the caller, which a port may not detect: two threads that wait,
 *          waiting in an interrupt, notifying or waiting while a CriticalSection is held,
 * destroying it while a thread waits.
 */
class Notification
{
    /* ## Constructors */
  public:
    /** @brief Create an object that nobody has notified */
    constexpr Notification() = default;

    Notification(const Notification &) = delete;
    Notification &operator=(const Notification &) = delete;

    ~Notification() = default;

    /* ## Methods */
  public:
    /**
     * @brief Wake the thread that waits, or the next one that will. It never waits
     *
     * It can be called in an interrupt where the port has them.
     */
    void notify();

    /** @brief Wait until notify() is called, or return at once if it was since the last wait */
    void wait();

    /**
     * @brief Wait as wait() does, but not after a deadline
     * @param deadline A time of Clock. One already past returns at once
     * @return true if notified, which then counts as a wait, false once Clock::now() has reached
     *         the deadline
     */
    [[nodiscard]] bool waitUntil(Clock::time_point deadline);

    /* ## Data members */
  private:
    /** @brief What the port needs, whose type it gives */
    NativeNotification m_native;
};

} // namespace act::os
