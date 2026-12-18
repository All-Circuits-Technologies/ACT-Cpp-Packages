// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"
#include "act_os/clock.hpp"
#include "act_os/mutex.hpp"
#include "act_timer/abs_timer_manager.hpp"

namespace act::timer
{

/**
 * @brief A manager whose time only moves when the test says, and whose passes run in the thread of
 *        the test
 *
 * Its time is exact: a call comes at its deadline. A timer destroyed during its call is an
 * assertion, from any thread: the passes run in the one of the test.
 *
 * The hooks run an action once, at a moment where another thread could do something, for a test
 * that runs in one thread. Each action holds one pointer at most, see foundation::PointerCallback.
 */
class ManualTimerManager final : public AbsTimerManager
{
    /* ## Constants */
  public:
    /** @brief The most passes that advance() makes at the same time */
    static constexpr int MOST_PASSES = 1000;

    /* ## Constructors */
  public:
    /** @param start The time when it is created */
    explicit ManualTimerManager(os::Clock::time_point start = {});

    ManualTimerManager(const ManualTimerManager &) = delete;
    ManualTimerManager &operator=(const ManualTimerManager &) = delete;
    ManualTimerManager(ManualTimerManager &&) = delete;
    ManualTimerManager &operator=(ManualTimerManager &&) = delete;

    /** @brief Its timers are destroyed before it */
    ~ManualTimerManager() = default;

    /* ## Methods */
  public:
    /**
     * @brief Move the time on, with a pass at each deadline in the way, at its time
     *
     * What is overdue is called at once. The time then is now() + duration.
     *
     * More than MOST_PASSES passes at the same time is an assertion: a callback that starts a
     * timer with First::NOW at each call would never let the time move.
     *
     * @param duration Zero or more: the time does not go back
     */
    void advance(os::Clock::duration duration);

    /** @brief Set the time, without a pass. It does not go back */
    void setNow(os::Clock::time_point time);

    /** @brief Make one pass at the time now */
    void runDue();

    /** @brief Run an action once, in the next pass that takes a timer, right before its call */
    void beforeNextCall(foundation::PointerCallback<> action);

    /** @brief Run an action once, at the next start or stop of a timer or at its destruction,
     *         before it */
    void beforeNextStartOrStop(foundation::PointerCallback<> action);

    /** @brief Run an action once, at the next start or stop of a timer or at its destruction,
     *         once it is made */
    void afterNextStartOrStop(foundation::PointerCallback<> action);

    /* ## Methods */
  private:
    [[nodiscard]] os::Clock::time_point readClock() const override;

    /** @brief Nothing to wake: the test makes the passes */
    void wake() override;

    /** @brief Always: the passes run in the thread of the test */
    [[nodiscard]] bool isPassThread() const override;

    void beforeCall() override;
    void beforeStartOrStop() override;
    void afterStartOrStop() override;

    /** @brief Set the time, which does not go back */
    void setTime(os::Clock::time_point time);

    /** @brief Take an action, which is then empty, and run it if it is set */
    void runOnce(foundation::PointerCallback<> &action);

    /* ## Data members */
  private:
    /** @brief Held to read or change the time and the actions */
    mutable os::Mutex m_mutex;

    os::Clock::time_point m_now;

    foundation::PointerCallback<> m_beforeCall;
    foundation::PointerCallback<> m_beforeStartOrStop;
    foundation::PointerCallback<> m_afterStartOrStop;
};

} // namespace act::timer
