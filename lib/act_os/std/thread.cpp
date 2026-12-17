// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/thread.hpp"

#include "act_foundation/pointer_callback.hpp"
#include "act_os_port/native_thread.hpp"
#include "act_os_port/thread_config.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <string_view>

#include <pthread.h>

namespace act::os
{
namespace
{

    /** @brief The size of a name in Linux, with its final zero */
    constexpr std::size_t NAME_SIZE = 16;

    /** @brief The object whose body the calling thread runs, null for the other threads */
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): one for each thread
    constinit thread_local const NativeThread *CURRENT = nullptr;

} // namespace

void Thread::launch(const ThreadConfig &config, foundation::PointerCallback<> body)
{
    assert(!m_native.isStarted && "a thread is joined before it starts again");

    // A copy, since the thread may read it once this function has returned
    std::array<char, NAME_SIZE> name{};
    const std::string_view given = config.name != nullptr ? config.name : "";
    given.copy(name.data(), name.size() - 1);

    m_native.isStarted = true;
    try
    {
        m_native.thread.emplace([native = &m_native, body, name]() {
            CURRENT = native;
            if (name.front() != '\0')
            {
                pthread_setname_np(pthread_self(), name.data());
            }
            body();
        });
    }
    catch (...)
    {
        m_native.isStarted = false;
        throw;
    }
}

void Thread::join()
{
    assert(!isCurrent() && "a thread does not join itself");
    // Before the look at the thread, which the other one is about to clear
    [[maybe_unused]] const bool isJoinedByAnother = m_native.isJoining.exchange(true);
    assert(!isJoinedByAnother && "one thread at a time joins a thread");
    assert(m_native.thread.has_value() && "a thread is started before it is joined");

    m_native.thread->join();
    m_native.thread.reset();
    m_native.isStarted = false;
    m_native.isJoining = false;
}

bool Thread::isStarted() const
{
    return m_native.isStarted;
}

bool Thread::isCurrent() const
{
    return CURRENT == &m_native;
}

} // namespace act::os
