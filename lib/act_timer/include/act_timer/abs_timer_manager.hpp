// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/clock.hpp"
#include "act_os/mutex.hpp"
#include "act_timer/timer.hpp"

#include <atomic>
#include <cstdint>

namespace act::timer
{

/**
 * @brief The manager of timers, seen by a component: its time, and the list of its timers
 *
 * It holds the timers that run, sorted by deadline then by start, and the rules of their calls. An
 * implementation gives the time and the thread of the passes, which call the timers one at a time.
 *
 * A component reads the time from its manager, so that a test can control it.
 *
 * Its timers do not outlive it: destroying it while one exists is an assertion. It is never
 * deleted through this interface: its destructor is protected and not virtual.
 */
class AbsTimerManager
{
    /* ## Constructors */
  public:
    AbsTimerManager(const AbsTimerManager &) = delete;
    AbsTimerManager &operator=(const AbsTimerManager &) = delete;
    AbsTimerManager(AbsTimerManager &&) = delete;
    AbsTimerManager &operator=(AbsTimerManager &&) = delete;

    /* ## Methods */
  public:
    /**
     * @brief Get the time of this manager, from any thread
     *
     * Under FreeRTOS, from an interrupt too, unless the implementation says otherwise. It is not
     * virtual: some compilers ignore [[nodiscard]] on a virtual call.
     */
    [[nodiscard]] os::Clock::time_point now() const
    {
        return readClock();
    }

    /* ## Constructors */
  protected:
    /**
     * @brief Create a manager without timer
     * @param precision How far the real time can be ahead of now(). It is added to each delay, so
     *                  that a call never comes before its time
     */
    explicit AbsTimerManager(os::Clock::duration precision);

    /** @brief Not virtual: a manager is never deleted through the interface */
    ~AbsTimerManager();

    /* ## Methods */
  protected:
    /**
     * @brief Make one pass, in the thread of the passes
     *
     * It reads the time once, then calls each timer due, one at a time, outside the lock of the
     * list. A timer started during the pass is not due in it, and a periodic one is called once.
     */
    void runDue();

    /** @brief Get the deadline of the first timer, Clock::time_point::max() if none runs */
    [[nodiscard]] os::Clock::time_point nextDeadline() const;

    /** @brief Get the time of the implementation */
    [[nodiscard]] virtual os::Clock::time_point readClock() const = 0;

    /**
     * @brief Wake the thread of the passes: a start made its timer the first one
     *
     * Called outside the lock, in the thread of the start, which may be the one of the passes.
     */
    virtual void wake() = 0;

    /**
     * @brief Tell if the caller runs the passes, and so cannot wait for the end of a call
     *
     * A timer destroyed during its call by such a caller is an assertion.
     */
    [[nodiscard]] virtual bool isPassThread() const = 0;

    /** @brief Called in a pass right before each call, outside the lock */
    virtual void beforeCall()
    {
    }

    /** @brief Called before each start or stop of a timer, and at its destruction */
    virtual void beforeStartOrStop()
    {
    }

    /** @brief Called after each start or stop of a timer, and at its destruction */
    virtual void afterStartOrStop()
    {
    }

    /* ## Methods */
  private:
    friend class Timer;

    /** @brief Count a new timer */
    void attach();

    /**
     * @brief Start a timer, or start it again
     * @param first The time to its first call, without the precision
     * @param period Zero for a single call
     */
    void start(Timer &timer, os::Clock::duration first, os::Clock::duration period);

    /** @brief Stop a timer, if it runs */
    void stop(Timer &timer);

    /**
     * @brief Stop a timer being destroyed, wait for the end of its call, then forget it
     *
     * A start made by the call in progress then does nothing: that call is the last one.
     */
    void release(Timer &timer);

    /**
     * @brief Put a timer in the list at its first deadline, under the lock
     * @param first The time to its first call, without the precision
     * @param period Zero for a single call
     * @return Whether it is now the first one. False for a timer being destroyed, left as it is
     */
    [[nodiscard]] bool link(Timer &timer, os::Clock::duration first, os::Clock::duration period);

    /**
     * @brief Take a timer off the list, if it is in, and change the number of its start
     * @param isReleased Whether it is being destroyed: a start then does nothing
     * @return Whether it is being called
     */
    [[nodiscard]] bool takeOff(Timer &timer, bool isReleased);

    /**
     * @brief Take the first timer due, under the lock, and mark it as called
     *
     * A periodic one is put back at its next deadline.
     *
     * @param pass The time of the pass
     * @param passOrder The rank of the first start made during the pass
     * @param start Set to the number of the start of the timer, if one is due
     * @return The timer due, null if none is
     */
    [[nodiscard]] Timer *takeDue(os::Clock::time_point pass,
                                 std::uint64_t passOrder,
                                 Timer::StartId &start);

    /** @brief Put a timer in the list, after those due before it or at the same time. Under lock */
    void insert(Timer &timer);

    /** @brief Take a timer that is in the list out of it. Under the lock */
    void unlink(Timer &timer);

    /* ## Data members */
  private:
    /** @brief Held to read or change the list, and the timers in it */
    mutable os::Mutex m_mutex;

    /** @brief Held by the thread of the passes during each call, and by a destructor that waits */
    os::Mutex m_callMutex;

    /** @brief The timer of the first deadline, under the lock */
    Timer *m_head = nullptr;

    /** @brief The timer being called, null if none. Under the lock, and set with m_callMutex */
    const Timer *m_calling = nullptr;

    /** @brief The rank of the next start, under the lock */
    std::uint64_t m_nextOrder = 0;

    /** @brief Added to each delay: how far the real time can be ahead of readClock() */
    os::Clock::duration m_precision;

    /** @brief The timers that exist */
    std::atomic<std::uint32_t> m_timersNb = 0;
};

} // namespace act::timer
