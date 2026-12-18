// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file unlimited_queue.hpp
 * @brief Queue of ActiveObject without a capacity. It is not for the users of the library
 */

#include "act_os/critical_section.hpp"

#include <list>
#include <mutex>
#include <utility>

namespace act::ao::detail
{

/**
 * @brief Queue without a limit, whose messages are allocated one by one
 *
 * Any thread pushes, and one only reads and pops. The caller holds the critical section, except for
 * Prepare(), and for pop() and clear(), which take it. Nothing is allocated, copied nor destroyed
 * while it is held.
 */
template <typename TMsg>
class UnlimitedQueue
{
    /* ## Types */
  public:
    /** @brief A message that push() only has to link. If it is refused, its owner destroys it */
    using Prepared = std::list<TMsg>;

    /* ## Methods */
  public:
    /** @brief Allocate a message, outside the critical section */
    template <typename TArg>
    [[nodiscard]] static Prepared Prepare(TArg &&msg)
    {
        Prepared prepared;
        prepared.emplace_back(std::forward<TArg>(msg));
        return prepared;
    }

    /**
     * @brief Link a message at the end
     * @return true: the queue is never full
     */
    [[nodiscard]] bool push(Prepared &&prepared)
    {
        m_messages.splice(m_messages.end(), std::move(prepared));
        return true;
    }

    /** @brief Get the oldest message, which stays in place until pop(). Null if there is none */
    [[nodiscard]] const TMsg *front() const
    {
        return m_messages.empty() ? nullptr : &m_messages.front();
    }

    /**
     * @brief Unlink the oldest message, then destroy it. There must be one
     *
     * The message is destroyed outside the section: its destructor may take time, or post.
     */
    void pop(os::CriticalSection &section)
    {
        std::list<TMsg> popped;
        const std::lock_guard lock(section);
        popped.splice(popped.end(), m_messages, m_messages.begin());
    }

    /** @brief Destroy the messages left. Nobody may push any more */
    void clear(os::CriticalSection & /*section*/)
    {
        m_messages.clear();
    }

    /* ## Data members */
  private:
    /** @brief The oldest first, the message in hand included */
    std::list<TMsg> m_messages;
};

} // namespace act::ao::detail
