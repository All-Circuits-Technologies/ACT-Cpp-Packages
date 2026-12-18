// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/clock.hpp"
#include "act_os/notification.hpp"
#include "act_os/thread.hpp"
#include "act_timer/abs_timer_manager.hpp"

#include <atomic>

namespace act::timer
{

/**
 * @brief The manager of timers on the time of os::Clock, whose thread calls them
 *
 * Its thread makes a pass, then sleeps until the next deadline, or until a start makes a timer the
 * first one. A call is late by os::Clock::PRECISION at most, plus what the scheduler adds: a tick
 * under FreeRTOS.
 *
 * Timers are started before the thread, or while it is stopped: their calls come once it runs. A
 * slow callback delays the others: give such timers a manager of their own.
 *
 * start(), stop() and the destructor are called by one thread at a time, never from a callback.
 * Under FreeRTOS, never from an interrupt.
 *
 * @warning stop() and the destructor wait for the call in progress: calling them while holding a
 *          lock that a callback takes blocks for ever.
 */
class TimerManager final : public AbsTimerManager
{
    /* ## Constructors */
  public:
    /** @brief Create a manager whose thread is not started */
    TimerManager();

    TimerManager(const TimerManager &) = delete;
    TimerManager &operator=(const TimerManager &) = delete;
    TimerManager(TimerManager &&) = delete;
    TimerManager &operator=(TimerManager &&) = delete;

    /**
     * @brief Stop the thread, as stop() does
     *
     * Its timers are destroyed before it, which is an assertion.
     */
    ~TimerManager();

    /* ## Methods */
  public:
    /**
     * @brief Start the thread, which calls the timers due at once
     *
     * Starting it twice without a stop is an assertion of act_os.
     *
     * @param config The thread, whose priority is the one of the callbacks
     */
    void start(const os::ThreadConfig &config);

    /**
     * @brief Stop the thread, once its call in progress ends. The timers keep running, without
     * calls
     *
     * The calls of the deadlines passed while stopped come at the next start, once each. It does
     * nothing if the thread is not started. Calling it from a callback is an assertion of act_os.
     */
    void stop();

    /* ## Methods */
  private:
    [[nodiscard]] os::Clock::time_point readClock() const override;

    void wake() override;

    [[nodiscard]] bool isPassThread() const override;

    /** @brief The body of the thread: passes, then sleeps, until stop() */
    void run();

    /* ## Data members */
  private:
    /** @brief Wakes the thread: an earlier deadline, or a stop */
    os::Notification m_wake;

    std::atomic<bool> m_isStopping = false;

    os::Thread m_thread;
};

} // namespace act::timer
