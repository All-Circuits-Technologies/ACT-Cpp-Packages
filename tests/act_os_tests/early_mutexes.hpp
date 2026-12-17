// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/mutex.hpp"
#include "act_os/recursive_mutex.hpp"

namespace act::os
{

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): used by main, then by the tests

/** @brief Taken before the scheduler starts, then used by the tests */
extern constinit Mutex EARLY_MUTEX;
extern constinit RecursiveMutex EARLY_RECURSIVE_MUTEX;

/** @brief What EARLY_MUTEX.try_lock() returned before the scheduler started */
extern constinit bool IS_EARLY_TRY_LOCK_OK;

// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

} // namespace act::os
