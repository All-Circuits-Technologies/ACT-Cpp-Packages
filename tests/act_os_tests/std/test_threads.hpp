// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/thread.hpp"

#include <chrono>
#include <cstddef>
#include <functional>
#include <thread>
#include <utility>
#include <vector>

namespace act::os
{

/** @brief Thread that starts a body at once. Its destructor waits for the end of the body */
class TestThread
{
    /* ## Constructors */
  public:
    explicit TestThread(std::function<void()> body)
        : m_thread(std::move(body))
    {
    }

    TestThread(const TestThread &) = delete;
    TestThread &operator=(const TestThread &) = delete;

    ~TestThread()
    {
        m_thread.join();
    }

    /* ## Data members */
  private:
    std::thread m_thread;
};

/**
 * @brief Get the config of a thread
 *
 * The arguments are for the ports where a thread has a priority, and needs its own stack.
 */
inline ThreadConfig TestConfig(std::size_t /*stack*/ = 0, bool /*isUrgent*/ = false)
{
    return {.name = "test"};
}

/** @brief Make the calling thread sleep. With 0, it only lets the others run */
inline void SleepMs(int durationMs)
{
    if (durationMs == 0)
    {
        std::this_thread::yield();
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(durationMs));
}

/** @brief Run a body in an interrupt where the port has them: not here */
template <typename TBody>
void RunInInterrupt(const TBody &body)
{
    body();
}

/**
 * @brief Run the same body in several threads at once, and wait for all of them
 */
inline void RunInThreads(int threadsNb, const std::function<void()> &body)
{
    std::vector<std::thread> threads;
    threads.reserve(threadsNb);
    for (int idx = 0; idx < threadsNb; ++idx)
    {
        threads.emplace_back(body);
    }
    for (auto &thread : threads)
    {
        thread.join();
    }
}

} // namespace act::os
