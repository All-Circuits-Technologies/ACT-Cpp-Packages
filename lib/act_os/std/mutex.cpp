// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/mutex.hpp"

#include "act_os_port/native_mutex.hpp"

#include <atomic>
#include <cassert>

namespace act::os
{
namespace
{

    /** @brief Its address tells the calling thread from the others */
    thread_local const char THIS_THREAD = 0;

    /** @brief Only the holder writes its mark, so a relaxed read tells if it is this thread */
    [[maybe_unused]] bool IsHeldByThisThread(const NativeMutex &native)
    {
        return native.holder.load(std::memory_order_relaxed) == &THIS_THREAD;
    }

} // namespace

void Mutex::lock()
{
    assert(!IsHeldByThisThread(m_native) && "a Mutex is not taken twice by the same thread");
    m_native.mutex.lock();
    m_native.holder.store(&THIS_THREAD, std::memory_order_relaxed);
}

bool Mutex::try_lock()
{
    assert(!IsHeldByThisThread(m_native) && "a Mutex is not taken twice by the same thread");
    if (!m_native.mutex.try_lock())
    {
        return false;
    }
    m_native.holder.store(&THIS_THREAD, std::memory_order_relaxed);
    return true;
}

void Mutex::unlock()
{
    assert(IsHeldByThisThread(m_native) && "a Mutex is given back by the thread that holds it");
    m_native.holder.store(nullptr, std::memory_order_relaxed);
    m_native.mutex.unlock();
}

} // namespace act::os
