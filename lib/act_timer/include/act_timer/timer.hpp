// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"
#include "act_os/clock.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>

namespace act::timer
{

class AbsTimerManager;

/**
 * @brief A call later, once after a delay or every period, in the thread of its manager
 *
 * A call never comes before its time, and a periodic timer does not drift. The callback receives
 * the number of the start that gave the call, which isCurrent() tells stale once the timer is
 * started again or stopped.
 *
 * It is started and stopped from any thread, its own callback included. Neither waits for a call in
 * progress. Under FreeRTOS, never from an interrupt nor inside a CriticalSection: assertions of
 * act_os.
 *
 * Declare it as the last member of its owner: it is then destroyed first, and its destructor waits
 * for a call in progress before what the callback uses is destroyed.
 *
 * It does not outlive its manager, and what its callback points at outlives it.
 */
class Timer final
{
    /* ## Types */
  public:
    /** @brief The number of a start, which changes at each start and each stop */
    using StartId = std::uint32_t;

    /** @brief When the first call of a periodic timer comes */
    enum class First
    {
        /** @brief After a period */
        AFTER_PERIOD,

        /** @brief At the next pass of the thread of the manager, never in the call of the start */
        NOW,
    };

    /* ## Constants */
  public:
    /** @brief The shortest delay or period */
    static constexpr os::Clock::duration MIN_DELAY = std::chrono::milliseconds(1);

    /** @brief The longest delay or period, far from the limit of os::Clock */
    static constexpr os::Clock::duration MAX_DELAY =
        std::chrono::duration_cast<os::Clock::duration>(std::chrono::years(100));

    /* ## Constructors */
  public:
    /**
     * @brief Create a stopped timer
     * @param manager Its manager, which outlives it
     * @param callback Called with the number of the start, in the thread of the manager. It holds
     *                 one pointer at most, see foundation::OnePointerCallable. What it points at
     *                 outlives the timer. It does not throw
     */
    template <typename TCallback>
        requires foundation::OnePointerCallable<TCallback, StartId>
    Timer(AbsTimerManager &manager, const TCallback &callback)
        : Timer(manager, Callback::Of(callback))
    {
    }

    Timer(const Timer &) = delete;
    Timer &operator=(const Timer &) = delete;
    Timer(Timer &&) = delete;
    Timer &operator=(Timer &&) = delete;

    /**
     * @brief Stop the timer, then wait for the end of its call in progress in another thread
     *
     * Once it returns, the timer is not touched nor called again.
     *
     * @warning Destroying it in its own callback is an assertion. Destroying it while holding a
     *          lock that its callback takes blocks for ever.
     */
    ~Timer();

    /* ## Methods */
  public:
    /**
     * @brief Start the timer for one call after a delay, or start it again if it runs
     * @param delay From MIN_DELAY to MAX_DELAY, which is an assertion. Shorter than a tick, it
     * waits a tick
     */
    void startOnce(os::Clock::duration delay);

    /**
     * @brief Start the timer for a call every period, or start it again if it runs
     *
     * Each deadline is the previous one plus the period. A pass late by a period or more drops the
     * missed deadlines, counted by missedPeriods(), and starts again from its time plus a period.
     *
     * @param period From MIN_DELAY to MAX_DELAY, which is an assertion
     * @param first When the first call comes
     */
    void startPeriodic(os::Clock::duration period, First first = First::AFTER_PERIOD);

    /** @brief Stop the timer, if it runs. It does not wait for a call in progress */
    void stop();

    /** @brief Tell if the timer is started, and neither stopped nor done with its single call */
    [[nodiscard]] bool isRunning() const;

    /**
     * @brief Tell if a number is the one of the last start, from any thread or interrupt
     *
     * It is no longer once the timer is started again or stopped. A single call that has come
     * leaves it current.
     *
     * @param start The number a call received
     */
    [[nodiscard]] bool isCurrent(StartId start) const;

    /**
     * @brief Get the number of periods dropped since the last start, from any thread
     *
     * It stops at UINT32_MAX.
     */
    [[nodiscard]] std::uint32_t missedPeriods() const;

    /* ## Types */
  private:
    using Callback = foundation::PointerCallback<StartId>;

    /* ## Constructors */
  private:
    /** @brief Create a stopped timer, known by its manager */
    Timer(AbsTimerManager &manager, Callback callback);

    /* ## Data members */
  private:
    friend class AbsTimerManager;

    /** @brief Its manager, which outlives it */
    AbsTimerManager &m_manager;

    /** @brief Called in the thread of the manager */
    Callback m_callback;

    /** @brief The next timer of the list. It and the next five are under the lock of the manager */
    Timer *m_next = nullptr;

    /** @brief The time of the next call */
    os::Clock::time_point m_deadline;

    /** @brief Zero for a single call */
    os::Clock::duration m_period{};

    /** @brief The rank of the start in the manager, for the order at the same deadline */
    std::uint64_t m_order = 0;

    /** @brief Whether the timer is in the list of the manager */
    bool m_isLinked = false;

    /** @brief Whether it is being destroyed: a start then does nothing */
    bool m_isReleased = false;

    /** @brief The number of the last start. Changed under the lock of the manager, read anywhere */
    std::atomic<StartId> m_startId = 0;

    /** @brief The periods dropped since the last start. The same */
    std::atomic<std::uint32_t> m_missedNb = 0;
};

} // namespace act::timer
