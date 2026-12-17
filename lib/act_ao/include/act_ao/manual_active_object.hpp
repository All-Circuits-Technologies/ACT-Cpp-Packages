// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_ao/abs_active_object.hpp"
#include "act_ao/abs_active_object_handler.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>

namespace act::ao
{

/**
 * @brief An active object without a thread, for the tests: they decide when a message runs
 *
 * Everything runs in the thread of the test, so nothing is protected. It allocates: it is not for a
 * microcontroller.
 *
 * The message being handled keeps its place in the queue until handle() returns.
 *
 * @tparam TMsg The type of the messages
 */
template <typename TMsg>
class ManualActiveObject final : public AbsActiveObject<TMsg>
{
    /* ## Constructors */
  public:
    /**
     * @brief Create an object with an empty queue
     * @param capacity The number of messages it holds at most, the one being handled included
     */
    explicit ManualActiveObject(std::size_t capacity)
        : m_capacity(capacity)
    {
    }

    /* ## Methods */
  public:
    /**
     * @brief Give the handler. Nothing runs before runOne() or runUntilIdle()
     *
     * Each start, even with the same handler, makes the next run call onStart().
     *
     * @param handler It must live as long as messages are run
     */
    void start(AbsActiveObjectHandler<TMsg> &handler)
    {
        m_handler = &handler;
        m_isStarted = false;
    }

    /**
     * @brief Call onStart() if it was not since start(), then handle the oldest message, if any
     * @return Whether a message was handled
     */
    bool runOne()
    {
        assert(m_handler != nullptr && "start() comes first");
        if (!m_isStarted)
        {
            m_isStarted = true;
            m_handler->onStart();
        }
        if (m_queue.empty())
        {
            return false;
        }
        // A deque keeps its messages in place when another is added
        m_handler->handle(m_queue.front());
        m_queue.pop_front();
        return true;
    }

    /** @brief Call onStart() if it was not since start(), then handle messages until the queue is
     * empty */
    void runUntilIdle()
    {
        while (runOne())
        {
        }
    }

    /** @brief Get the number of messages in the queue, the one being handled included */
    [[nodiscard]] std::size_t pending() const
    {
        return m_queue.size();
    }

    /** @brief Get the number of posts refused because the queue was full */
    [[nodiscard]] std::uint32_t refusedCount() const override
    {
        return m_refusedNb;
    }

    /* ## Methods */
  private:
    bool doPostEvent(const TMsg &msg) override
    {
        if (m_queue.size() >= m_capacity)
        {
            ++m_refusedNb;
            return false;
        }
        m_queue.push_back(msg);
        return true;
    }

    /* ## Data members */
  private:
    std::size_t m_capacity;

    /** @brief Given by start() */
    AbsActiveObjectHandler<TMsg> *m_handler = nullptr;

    /** @brief Whether onStart() was called since start() */
    bool m_isStarted = false;

    /** @brief The messages, the oldest first */
    std::deque<TMsg> m_queue;

    std::uint32_t m_refusedNb = 0;
};

} // namespace act::ao
