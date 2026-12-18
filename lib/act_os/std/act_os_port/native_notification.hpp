// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <mutex>

#include <pthread.h>

namespace act::os
{

/**
 * @brief Flag with the condition variable that tells its changes
 *
 * The condition variable is the one of POSIX, as the constructor of std::condition_variable is not
 * constexpr.
 */
struct NativeNotification
{
    constexpr NativeNotification() = default;

    NativeNotification(const NativeNotification &) = delete;
    NativeNotification &operator=(const NativeNotification &) = delete;

    ~NativeNotification();

    std::mutex mutex;
    pthread_cond_t condition = PTHREAD_COND_INITIALIZER;

    /** @brief Whether a notification waits for a thread. Under the mutex */
    bool isPending = false;
};

} // namespace act::os
