// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/clock.hpp"

#include <chrono>

namespace act::os
{

Clock::time_point Clock::now() noexcept
{
    // Set by the first call, about the start of the program. A global could be read by the
    // constructor of another global before it is set itself
    static const std::chrono::steady_clock::time_point START = std::chrono::steady_clock::now();

    return time_point(
        std::chrono::duration_cast<duration>(std::chrono::steady_clock::now() - START));
}

} // namespace act::os
