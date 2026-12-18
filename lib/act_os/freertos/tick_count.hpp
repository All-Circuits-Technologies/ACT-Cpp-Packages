// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <chrono>
#include <concepts>
#include <cstdint>
#include <limits>

namespace act::os::ticks
{

/**
 * @brief Get the ticks since the start of the program
 * @tparam TTick The type of the count of the kernel, which wraps
 * @param overflowsNb The number of times the count wrapped
 * @param count The count
 * @param initial The count when the program started
 */
template <std::unsigned_integral TTick>
constexpr std::uint64_t TicksSinceStart(std::uint64_t overflowsNb, TTick count, TTick initial)
{
    constexpr int bits = std::numeric_limits<TTick>::digits;
    // Modulo 2^64: a count of 64 bits that wrapped needs nothing more
    const std::uint64_t ticks = static_cast<std::uint64_t>(count) - initial;
    if constexpr (bits < std::numeric_limits<std::uint64_t>::digits)
    {
        return ticks + (overflowsNb << bits);
    }
    else
    {
        return ticks;
    }
}

/**
 * @brief Get the ticks of a wait, rounded up so that it does not end before the delay
 * @param delay More than zero
 * @param tick The duration of a tick
 * @param most The longest wait, in ticks
 */
template <std::unsigned_integral TTick>
constexpr TTick DelayToTicks(std::chrono::microseconds delay,
                             std::chrono::microseconds tick,
                             TTick most)
{
    // Without the sum of a rounding up, which a delay close to its maximum would overflow
    const auto ticks = static_cast<std::uint64_t>(delay / tick) +
                       (delay % tick != std::chrono::microseconds::zero());
    return ticks < most ? static_cast<TTick>(ticks) : most;
}

} // namespace act::os::ticks
