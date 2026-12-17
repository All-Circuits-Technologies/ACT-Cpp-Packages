// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "early_mutexes.hpp"

#include "act_os/mutex.hpp"
#include "act_os/recursive_mutex.hpp"

#include "before_scheduler.hpp"

namespace act::os
{

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): used by main, then by the tests
constinit Mutex EARLY_MUTEX;
constinit RecursiveMutex EARLY_RECURSIVE_MUTEX;
constinit bool IS_EARLY_TRY_LOCK_OK = false;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void UseBeforeTheScheduler()
{
    EARLY_MUTEX.lock();
    EARLY_MUTEX.unlock();
    IS_EARLY_TRY_LOCK_OK = EARLY_MUTEX.try_lock();
    EARLY_MUTEX.unlock();

    EARLY_RECURSIVE_MUTEX.lock();
    EARLY_RECURSIVE_MUTEX.lock();
    EARLY_RECURSIVE_MUTEX.unlock();
    EARLY_RECURSIVE_MUTEX.unlock();
}

} // namespace act::os
