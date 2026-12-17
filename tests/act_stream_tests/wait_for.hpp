// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "test_threads.hpp"

#include <atomic>
#include <chrono>

namespace act::stream
{

/**
 * @brief Wait until a flag is set, at most two seconds
 * @return Whether it was set
 */
inline bool WaitFor(const std::atomic<bool> &flag)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!flag.load())
    {
        if (std::chrono::steady_clock::now() > deadline)
        {
            return false;
        }
        os::SleepMs(1);
    }
    return true;
}

} // namespace act::stream
