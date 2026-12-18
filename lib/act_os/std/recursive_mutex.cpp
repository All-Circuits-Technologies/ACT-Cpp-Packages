// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/recursive_mutex.hpp"

#include "act_os_port/native_recursive_mutex.hpp"

#include <atomic>
#include <cassert>

namespace act::os
{
namespace
{

    /** @brief Its address tells the calling thread from the others */
    thread_local const char THIS_THREAD = 0;

} // namespace

void RecursiveMutex::lock()
{
    m_native.mutex.lock();
    m_native.holder.store(&THIS_THREAD, std::memory_order_relaxed);
    ++m_native.depth;
}

void RecursiveMutex::unlock()
{
    // Only the holder writes its mark, so a relaxed read tells if it is this thread
    assert(m_native.holder.load(std::memory_order_relaxed) == &THIS_THREAD &&
           "a RecursiveMutex is given back by the thread that holds it");
    --m_native.depth;
    if (m_native.depth == 0)
    {
        m_native.holder.store(nullptr, std::memory_order_relaxed);
    }
    m_native.mutex.unlock();
}

} // namespace act::os
