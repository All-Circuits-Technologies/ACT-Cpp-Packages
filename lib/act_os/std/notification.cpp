// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/notification.hpp"

#include "act_os/clock.hpp"
#include "act_os_port/native_notification.hpp"

#include <chrono>
#include <ctime>
#include <mutex>

#include <pthread.h>
#include <time.h> // NOLINT(modernize-deprecated-headers,hicpp-deprecated-headers): of POSIX

namespace act::os
{
namespace
{

    /** @brief Get the time of CLOCK_MONOTONIC, the clock of steady_clock, a duration from now */
    timespec MonotonicIn(Clock::duration delay)
    {
        constexpr long nanosecondsPerSecond = 1'000'000'000;
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(delay);
        const auto nanoseconds =
            std::chrono::duration_cast<std::chrono::nanoseconds>(delay - seconds);

        timespec time{};
        clock_gettime(CLOCK_MONOTONIC, &time);
        time.tv_sec += static_cast<std::time_t>(seconds.count());
        time.tv_nsec += static_cast<long>(nanoseconds.count());
        if (time.tv_nsec >= nanosecondsPerSecond)
        {
            ++time.tv_sec;
            time.tv_nsec -= nanosecondsPerSecond;
        }
        return time;
    }

} // namespace

NativeNotification::~NativeNotification()
{
    pthread_cond_destroy(&condition);
}

void Notification::notify()
{
    // Signalled under the mutex: once it is free, the thread that waits may destroy the object
    const std::lock_guard lock(m_native.mutex);
    m_native.isPending = true;
    pthread_cond_signal(&m_native.condition);
}

void Notification::wait()
{
    const std::lock_guard lock(m_native.mutex);
    while (!m_native.isPending)
    {
        pthread_cond_wait(&m_native.condition, m_native.mutex.native_handle());
    }
    m_native.isPending = false;
}

bool Notification::waitUntil(Clock::time_point deadline)
{
    const std::lock_guard lock(m_native.mutex);
    while (!m_native.isPending)
    {
        // Counted again from now after each wake: the zero of Clock is not that of the OS
        const Clock::duration left = deadline - Clock::now();
        if (left <= Clock::duration::zero())
        {
            return false;
        }
        // The monotonic clock, which a change of the time of day does not move
        const timespec end = MonotonicIn(left);
        pthread_cond_clockwait(&m_native.condition,
                               m_native.mutex.native_handle(),
                               CLOCK_MONOTONIC,
                               &end);
    }
    m_native.isPending = false;
    return true;
}

} // namespace act::os
