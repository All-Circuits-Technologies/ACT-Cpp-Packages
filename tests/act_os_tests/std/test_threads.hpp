// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <functional>
#include <thread>
#include <vector>

namespace act::os
{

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
