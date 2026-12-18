// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_ao/abs_active_object_handler.hpp"
#include "act_os/notification.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace act::ao
{

/** @brief What a Recorder keeps for onStart(), apart from any message */
constexpr int ON_START = -1000;

/**
 * @brief Keeps what its object calls, in order. It is read once the object is stopped
 *
 * It allocates nothing: under FreeRTOS, a task of the tests must not.
 */
class Recorder final : public AbsActiveObjectHandler<int>
{
    /* ## Methods */
  public:
    void onStart() override
    {
        add(ON_START);
    }

    void handle(const int &msg) override
    {
        add(msg);
    }

    /** @brief Get ON_START and the messages, in the order of the calls */
    [[nodiscard]] std::vector<int> log() const
    {
        const std::span calls = std::span(m_log).first(m_callsNb);
        return {calls.begin(), calls.end()};
    }

    /* ## Methods */
  private:
    void add(int call)
    {
        m_log.at(m_callsNb) = call;
        ++m_callsNb;
    }

    /* ## Constants */
  private:
    static constexpr std::size_t MAX_CALLS_NB = 1000;

    /* ## Data members */
  private:
    std::array<int, MAX_CALLS_NB> m_log{};
    std::size_t m_callsNb = 0;
};

/** @brief Counts the messages, and keeps the first one in hand until the test releases it */
class Holder final : public AbsActiveObjectHandler<int>
{
    /* ## Methods */
  public:
    void handle(const int & /*msg*/) override
    {
        if (m_handledNb == 0)
        {
            m_held.notify();
            m_released.wait();
        }
        ++m_handledNb;
    }

    /** @brief Wait until the first message is in hand */
    void waitUntilHeld()
    {
        m_held.wait();
    }

    /** @brief Let the first message go */
    void release()
    {
        m_released.notify();
    }

    /** @brief Get the number of messages handled. It is read once the object is stopped */
    [[nodiscard]] int handledNb() const
    {
        return m_handledNb;
    }

    /* ## Data members */
  private:
    os::Notification m_held;
    os::Notification m_released;
    int m_handledNb = 0;
};

} // namespace act::ao
