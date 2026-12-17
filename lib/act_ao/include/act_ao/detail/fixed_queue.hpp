// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file fixed_queue.hpp
 * @brief Queue of ActiveObject with a capacity. It is not for the users of the library
 */

#include "act_os/critical_section.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <mutex>
#include <new>
#include <type_traits>
#include <utility>

namespace act::ao::detail
{

/**
 * @brief Queue of a fixed size, in the memory of the object
 *
 * Any thread pushes, and one only reads and pops. The caller holds the critical section, except for
 * pop() and clear(), which take it.
 *
 * It must be cleared before its destruction.
 */
template <typename TMsg, std::size_t CAPACITY>
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init,hicpp-member-init): m_slots, see below
class FixedQueue
{
    /* ## Methods */
  public:
    /**
     * @brief Do what must be outside the critical section before push()
     * @return A new message, for push() to move it, if its copy may take time, allocate, or post.
     *         Otherwise the argument: push() copies its bytes
     */
    template <typename TArg>
    [[nodiscard]] static decltype(auto) Prepare(TArg &&msg)
    {
        if constexpr (std::is_trivially_copyable_v<TMsg>)
        {
            return std::forward<TArg>(msg);
        }
        else
        {
            return TMsg(std::forward<TArg>(msg));
        }
    }

    /**
     * @brief Build a message at the end
     * @param msg What Prepare() returned, left as it is when it is refused
     * @return false if the queue is full
     */
    template <typename TArg>
    [[nodiscard]] bool push(TArg &&msg)
    {
        if (m_count == CAPACITY)
        {
            return false;
        }
        std::size_t last = m_first + m_count;
        if (last >= CAPACITY)
        {
            last -= CAPACITY;
        }
        ::new (static_cast<void *>(m_slots[last].bytes.data())) TMsg(std::forward<TArg>(msg));
        ++m_count;
        return true;
    }

    /** @brief Get the oldest message, which keeps its slot until pop(). Null if there is none */
    [[nodiscard]] const TMsg *front()
    {
        return m_count == 0 ? nullptr : &first();
    }

    /**
     * @brief Destroy the oldest message, then free its slot. There must be one
     *
     * The message is destroyed outside the section: its destructor may take time, or post.
     */
    void pop(os::CriticalSection &section)
    {
        std::destroy_at(&first());
        const std::lock_guard lock(section);
        m_first = m_first + 1 == CAPACITY ? 0 : m_first + 1;
        --m_count;
    }

    /** @brief Destroy the messages left. Nobody may push any more */
    void clear(os::CriticalSection &section)
    {
        while (front() != nullptr)
        {
            pop(section);
        }
    }

    /* ## Types */
  private:
    /** @brief The memory of a message */
    struct Slot
    {
        alignas(TMsg) std::array<std::byte, sizeof(TMsg)> bytes;
    };

    /* ## Methods */
  private:
    /** @brief Get the message of the first slot, which is in use */
    TMsg &first()
    {
        // push() built a message there. Through void, since the slot is aligned but not its bytes
        void *slot = m_slots[m_first].bytes.data();
        return *std::launder(static_cast<TMsg *>(slot));
    }

    /* ## Data members */
  private:
    /** @brief Not initialized: only the slots in use hold a message */
    std::array<Slot, CAPACITY> m_slots;

    /** @brief The slot of the oldest message. Only the one that pops changes it */
    std::size_t m_first = 0;

    /** @brief The number of slots in use, the message in hand included */
    std::size_t m_count = 0;
};

} // namespace act::ao::detail
