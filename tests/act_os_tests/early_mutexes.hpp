// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/clock.hpp"
#include "act_os/critical_section.hpp"
#include "act_os/mutex.hpp"
#include "act_os/notification.hpp"
#include "act_os/recursive_mutex.hpp"
#include "act_os/thread.hpp"

#include <atomic>

namespace act::os
{

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): used by main, then by the tests

/** @brief Taken before the scheduler starts, then used by the tests */
extern constinit Mutex EARLY_MUTEX;
extern constinit RecursiveMutex EARLY_RECURSIVE_MUTEX;
extern constinit CriticalSection EARLY_SECTION;

/** @brief What EARLY_MUTEX.try_lock() returned before the scheduler started */
extern constinit bool IS_EARLY_TRY_LOCK_OK;

/** @brief How many times EARLY_SECTION was taken before the scheduler started */
extern constinit int EARLY_SECTION_USES_NB;

/** @brief Notified before the scheduler starts, then waited for by a test */
extern constinit Notification EARLY_NOTIFICATION;

/**
 * @brief Started before the scheduler, then joined by a test
 *
 * It is never destroyed: the other tests do not join it, and there is no scheduler after main.
 */
extern Thread &EARLY_THREAD;

/** @brief Set by the body of EARLY_THREAD */
extern constinit std::atomic<bool> IS_EARLY_THREAD_RUN;

/** @brief What Clock::now() returned before the scheduler started */
extern constinit Clock::time_point EARLY_TIME;

/** @brief Whether the tick was masked before and after that reading */
extern constinit bool IS_MASKED_BEFORE_EARLY_TIME;
extern constinit bool IS_MASKED_AFTER_EARLY_TIME;

// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

} // namespace act::os
