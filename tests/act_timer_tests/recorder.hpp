// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/clock.hpp"
#include "act_timer/abs_timer_manager.hpp"
#include "act_timer/timer.hpp"

#include <functional>
#include <vector>

namespace act::timer
{

/** @brief Records each call of a timer, and runs an action in it */
class Recorder
{
    /* ## Constructors */
  public:
    /**
     * @param manager Whose time each call records
     * @param id Written to the order at each call
     * @param order Shared by several recorders, to tell the order of their calls. Null if none
     */
    explicit Recorder(const AbsTimerManager &manager, int id = 0, std::vector<int> *order = nullptr)
        : m_manager(manager),
          m_id(id),
          m_order(order)
    {
    }

    /* ## Methods */
  public:
    /** @brief Record a call, then run the action, if any */
    void onCall(Timer::StartId start)
    {
        calls.push_back(m_manager.now().time_since_epoch());
        starts.push_back(start);
        if (m_order != nullptr)
        {
            m_order->push_back(m_id);
        }
        if (action)
        {
            action();
        }
    }

    /* ## Data members */
  public:
    /** @brief The time of each call */
    std::vector<os::Clock::duration> calls;

    /** @brief The number of the start of each call */
    std::vector<Timer::StartId> starts;

    /** @brief Run in each call, after it is recorded */
    std::function<void()> action;

  private:
    const AbsTimerManager &m_manager;
    int m_id;
    std::vector<int> *m_order;
};

/** @brief A timer that calls a recorder. The test can destroy it when it wants, from a call too */
struct RecordedTimer
{
    explicit RecordedTimer(AbsTimerManager &manager, int id = 0, std::vector<int> *order = nullptr)
        : recorder(manager, id, order),
          timer(manager, [this](Timer::StartId start) { recorder.onCall(start); })
    {
    }

    Recorder recorder;
    Timer timer;
};

} // namespace act::timer
