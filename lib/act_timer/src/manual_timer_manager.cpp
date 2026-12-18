// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_timer/manual_timer_manager.hpp"

#include "act_foundation/pointer_callback.hpp"
#include "act_os/assert.hpp"
#include "act_os/clock.hpp"
#include "act_timer/abs_timer_manager.hpp"

#include <mutex>
#include <utility>

namespace act::timer
{

ManualTimerManager::ManualTimerManager(os::Clock::time_point start)
    : AbsTimerManager(os::Clock::duration::zero()),
      m_now(start)
{
}

void ManualTimerManager::advance(os::Clock::duration duration)
{
    ACT_OS_ASSERT(duration >= os::Clock::duration::zero() &&
                  "the time of a manager does not go back");
    const os::Clock::time_point end = now() + duration;

    // Until no deadline is left in the way. A call may start a timer, or move the time
    int passesNb = 0;
    for (os::Clock::time_point next = nextDeadline(); next <= end; next = nextDeadline())
    {
        if (next > now())
        {
            setTime(next);
            passesNb = 0;
        }
        ++passesNb;
        ACT_OS_ASSERT(
            passesNb <= MOST_PASSES &&
            "advance() makes MOST_PASSES passes at the same time at most: a callback starts a "
            "timer with First::NOW at each call, so the time cannot move");
        AbsTimerManager::runDue();
    }
    if (end > now())
    {
        setTime(end);
    }
}

void ManualTimerManager::setNow(os::Clock::time_point time)
{
    setTime(time);
}

void ManualTimerManager::runDue()
{
    AbsTimerManager::runDue();
}

void ManualTimerManager::beforeNextCall(foundation::PointerCallback<> action)
{
    const std::lock_guard lock(m_mutex);
    m_beforeCall = action;
}

void ManualTimerManager::beforeNextStartOrStop(foundation::PointerCallback<> action)
{
    const std::lock_guard lock(m_mutex);
    m_beforeStartOrStop = action;
}

void ManualTimerManager::afterNextStartOrStop(foundation::PointerCallback<> action)
{
    const std::lock_guard lock(m_mutex);
    m_afterStartOrStop = action;
}

os::Clock::time_point ManualTimerManager::readClock() const
{
    const std::lock_guard lock(m_mutex);
    return m_now;
}

void ManualTimerManager::wake()
{
}

bool ManualTimerManager::isPassThread() const
{
    return true;
}

void ManualTimerManager::beforeCall()
{
    runOnce(m_beforeCall);
}

void ManualTimerManager::beforeStartOrStop()
{
    runOnce(m_beforeStartOrStop);
}

void ManualTimerManager::afterStartOrStop()
{
    runOnce(m_afterStartOrStop);
}

void ManualTimerManager::setTime(os::Clock::time_point time)
{
    const std::lock_guard lock(m_mutex);
    ACT_OS_ASSERT(time >= m_now && "the time of a manager does not go back");
    m_now = time;
}

void ManualTimerManager::runOnce(foundation::PointerCallback<> &action)
{
    foundation::PointerCallback<> taken;
    {
        const std::lock_guard lock(m_mutex);
        taken = std::exchange(action, {});
    }
    // Outside the lock: the action may start a timer, or move the time
    if (taken)
    {
        taken();
    }
}

} // namespace act::timer
