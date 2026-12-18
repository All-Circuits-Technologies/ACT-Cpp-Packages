// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/native_clock.hpp"

#include <chrono>
#include <cstdint>
#include <ratio>

namespace act::os
{

/**
 * @brief Steady clock of the OS, a clock of std::chrono in microseconds on every port
 *
 * Its zero is near the start of the program, and not a date: the first use of the clock on Linux,
 * the start of the scheduler under FreeRTOS. On 64 bits, it does not wrap in the life of a device.
 * It never goes back, and a change of the time of day does not move it.
 *
 * now() can be called from any thread, and from an interrupt and before the scheduler starts where
 * the port has them.
 */
class Clock
{
    /* ## Types */
  public:
    // NOLINTBEGIN(readability-identifier-naming): names imposed by the standard (Cpp17Clock)
    using rep = std::int64_t;
    using period = std::micro;
    using duration = std::chrono::microseconds;
    using time_point = std::chrono::time_point<Clock>;

    /* ## Constants */
  public:
    /** @brief It never goes back */
    static constexpr bool is_steady = true;
    // NOLINTEND(readability-identifier-naming)

    /**
     * @brief The step of now(): the real time is ahead of what it returns by less than this
     *
     * The tick under FreeRTOS. A wait that counts a delay from now() adds it, so as not to cut the
     * delay.
     */
    static constexpr duration PRECISION = NativeClock::PRECISION;

    /* ## Methods */
  public:
    /** @brief Get the time since the zero of the clock */
    // NOLINTNEXTLINE(readability-identifier-naming): name imposed by the standard (Cpp17Clock)
    [[nodiscard]] static time_point now() noexcept;
};

} // namespace act::os
