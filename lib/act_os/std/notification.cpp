// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/notification.hpp"

#include "act_os_port/native_notification.hpp"

#include <mutex>

#include <pthread.h>

namespace act::os
{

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

} // namespace act::os
