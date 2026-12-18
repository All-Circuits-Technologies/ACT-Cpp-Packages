// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_timer/timer.hpp"

#include "act_os/assert.hpp"
#include "act_os/clock.hpp"
#include "act_timer/abs_timer_manager.hpp"

#include <cstdint>
#include <mutex>

namespace act::timer
{

Timer::Timer(AbsTimerManager &manager, Callback callback)
    : m_manager(manager),
      m_callback(callback)
{
    m_manager.attach();
}

Timer::~Timer()
{
    m_manager.release(*this);
}

void Timer::startOnce(os::Clock::duration delay)
{
    ACT_OS_ASSERT(delay >= MIN_DELAY && "a delay or a period is 1 ms at least");
    ACT_OS_ASSERT(delay <= MAX_DELAY && "a delay or a period is 100 years at most");
    m_manager.start(*this, delay, os::Clock::duration::zero());
}

void Timer::startPeriodic(os::Clock::duration period, First first)
{
    ACT_OS_ASSERT(period >= MIN_DELAY && "a delay or a period is 1 ms at least");
    ACT_OS_ASSERT(period <= MAX_DELAY && "a delay or a period is 100 years at most");
    m_manager.start(*this, first == First::NOW ? os::Clock::duration::zero() : period, period);
}

void Timer::stop()
{
    m_manager.stop(*this);
}

bool Timer::isRunning() const
{
    const std::lock_guard lock(m_manager.m_mutex);
    return m_isLinked;
}

bool Timer::isCurrent(StartId start) const
{
    return m_startId == start;
}

std::uint32_t Timer::missedPeriods() const
{
    return m_missedNb;
}

} // namespace act::timer
