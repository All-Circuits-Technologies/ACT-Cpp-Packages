// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_timer/abs_timer_manager.hpp"

#include "act_os/assert.hpp"
#include "act_os/clock.hpp"
#include "act_timer/timer.hpp"

#include <cstdint>
#include <limits>
#include <mutex>

namespace act::timer
{

AbsTimerManager::AbsTimerManager(os::Clock::duration precision)
    : m_precision(precision)
{
}

AbsTimerManager::~AbsTimerManager()
{
    ACT_OS_ASSERT(m_timersNb == 0 && "a timer manager is destroyed after its timers");
}

void AbsTimerManager::runDue()
{
    // Read once: a periodic timer put back in the list is not due again in this pass
    const os::Clock::time_point pass = readClock();
    std::uint64_t passOrder = 0;
    {
        const std::lock_guard lock(m_mutex);
        passOrder = m_nextOrder;
    }

    while (true)
    {
        // Held from the take to the end of the call: a destructor that sees the mark waits here
        const std::lock_guard callLock(m_callMutex);
        Timer::StartId start = 0;
        const Timer *timer = takeDue(pass, passOrder, start);
        if (timer == nullptr)
        {
            return;
        }

        beforeCall();
        // Outside the lock of the list: the callback may start or stop any timer
        timer->m_callback(start);

        const std::lock_guard lock(m_mutex);
        m_calling = nullptr;
    }
}

os::Clock::time_point AbsTimerManager::nextDeadline() const
{
    const std::lock_guard lock(m_mutex);
    return m_head != nullptr ? m_head->m_deadline : os::Clock::time_point::max();
}

void AbsTimerManager::attach()
{
    ++m_timersNb;
}

void AbsTimerManager::start(Timer &timer, os::Clock::duration first, os::Clock::duration period)
{
    beforeStartOrStop();
    const bool isFirst = link(timer, first, period);
    afterStartOrStop();

    if (isFirst)
    {
        wake();
    }
}

void AbsTimerManager::stop(Timer &timer)
{
    beforeStartOrStop();
    // A stop waits for no call
    static_cast<void>(takeOff(timer, false));
    afterStartOrStop();
}

void AbsTimerManager::release(Timer &timer)
{
    beforeStartOrStop();
    bool isCalled = takeOff(timer, true);
    afterStartOrStop();

    // Checked again after the call: it may have started its timer again, which did nothing
    while (isCalled)
    {
        ACT_OS_ASSERT(!isPassThread() && "a timer is not destroyed by its own callback");
        // Taken once the call has ended. The lock of the list is not held, as the call may take it
        {
            const std::lock_guard callLock(m_callMutex);
        }
        isCalled = takeOff(timer, true);
    }
    --m_timersNb;
}

bool AbsTimerManager::link(Timer &timer, os::Clock::duration first, os::Clock::duration period)
{
    const std::lock_guard lock(m_mutex);
    // Only its own callback starts a timer being destroyed: the call in progress is its last
    if (timer.m_isReleased)
    {
        return false;
    }
    if (timer.m_isLinked)
    {
        unlink(timer);
    }
    // The real time may be ahead of the clock: the precision keeps the delay whole
    timer.m_deadline = readClock() + first + m_precision;
    timer.m_period = period;
    timer.m_order = m_nextOrder;
    ++m_nextOrder;
    timer.m_missedNb = 0;
    ++timer.m_startId;
    insert(timer);
    return m_head == &timer;
}

bool AbsTimerManager::takeOff(Timer &timer, bool isReleased)
{
    const std::lock_guard lock(m_mutex);
    timer.m_isReleased = timer.m_isReleased || isReleased;
    if (timer.m_isLinked)
    {
        unlink(timer);
    }
    // Even if it does not run: a call already taken becomes stale
    ++timer.m_startId;
    return m_calling == &timer;
}

Timer *AbsTimerManager::takeDue(os::Clock::time_point pass,
                                std::uint64_t passOrder,
                                Timer::StartId &start)
{
    const std::lock_guard lock(m_mutex);
    // One started during the pass is after those started before, even at the same deadline
    Timer *timer = m_head;
    if (timer == nullptr || timer->m_deadline > pass || timer->m_order >= passOrder)
    {
        return nullptr;
    }

    unlink(*timer);
    if (timer->m_period > os::Clock::duration::zero())
    {
        timer->m_deadline += timer->m_period;
        if (timer->m_deadline <= pass)
        {
            // Late by a period or more: the missed deadlines are dropped
            const auto missedNb =
                static_cast<std::uint64_t>((pass - timer->m_deadline) / timer->m_period) + 1;
            const std::uint64_t total = timer->m_missedNb + missedNb;
            timer->m_missedNb =
                static_cast<std::uint32_t>(total < std::numeric_limits<std::uint32_t>::max()
                                               ? total
                                               : std::numeric_limits<std::uint32_t>::max());
            timer->m_deadline = pass + timer->m_period + m_precision;
        }
        insert(*timer);
    }

    start = timer->m_startId;
    m_calling = timer;
    return timer;
}

void AbsTimerManager::insert(Timer &timer)
{
    // After those of an earlier deadline, and those of the same deadline started before
    Timer **link = &m_head;
    while (*link != nullptr &&
           ((*link)->m_deadline < timer.m_deadline ||
            ((*link)->m_deadline == timer.m_deadline && (*link)->m_order < timer.m_order)))
    {
        link = &(*link)->m_next;
    }
    timer.m_next = *link;
    timer.m_isLinked = true;
    *link = &timer;
}

void AbsTimerManager::unlink(Timer &timer)
{
    Timer **link = &m_head;
    while (*link != &timer)
    {
        link = &(*link)->m_next;
    }
    *link = timer.m_next;
    timer.m_next = nullptr;
    timer.m_isLinked = false;
}

} // namespace act::timer
