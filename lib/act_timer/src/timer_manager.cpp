// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_timer/timer_manager.hpp"

#include "act_os/clock.hpp"
#include "act_os/thread.hpp"
#include "act_timer/abs_timer_manager.hpp"

namespace act::timer
{

TimerManager::TimerManager()
    : AbsTimerManager(os::Clock::PRECISION)
{
}

TimerManager::~TimerManager()
{
    stop();
}

void TimerManager::start(const os::ThreadConfig &config)
{
    // Started twice, the thread asserts: the flag of the running one stays as it is
    if (!m_thread.isStarted())
    {
        m_isStopping = false;
    }
    m_thread.start(config, [this]() { run(); });
}

void TimerManager::stop()
{
    if (!m_thread.isStarted())
    {
        return;
    }
    m_isStopping = true;
    m_wake.notify();
    m_thread.join();
}

os::Clock::time_point TimerManager::readClock() const
{
    return os::Clock::now();
}

void TimerManager::wake()
{
    m_wake.notify();
}

bool TimerManager::isPassThread() const
{
    return m_thread.isCurrent();
}

void TimerManager::run()
{
    while (!m_isStopping)
    {
        runDue();
        // A start after this read notifies, and the wait then returns at once
        const os::Clock::time_point next = nextDeadline();
        if (m_isStopping)
        {
            return;
        }
        if (next == os::Clock::time_point::max())
        {
            m_wake.wait();
        }
        else
        {
            static_cast<void>(m_wake.waitUntil(next));
        }
    }
}

} // namespace act::timer
