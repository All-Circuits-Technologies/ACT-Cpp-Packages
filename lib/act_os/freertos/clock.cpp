// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/clock.hpp"

#include "act_os/critical_section.hpp"
#include "tick_count.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <cstdint>
#include <mutex>

namespace act::os
{
namespace
{

    /**
     * @brief Keeps the tick away while its count and the number of its overflows are read
     *
     * One for every caller: on one core, nothing else takes it while it is held.
     */
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): shared by the callers
    constinit CriticalSection SECTION;

} // namespace

Clock::time_point Clock::now() noexcept
{
    // Both together, from a task, an interrupt, or before the scheduler starts
    TimeOut_t state{};
    {
        const std::lock_guard lock(SECTION);
        vTaskInternalSetTimeOutState(&state);
    }

    // The count may start close to its overflow, to test it
    const std::uint64_t elapsed =
        ticks::TicksSinceStart<TickType_t>(static_cast<std::uint64_t>(state.xOverflowCount),
                                           state.xTimeOnEntering,
                                           configINITIAL_TICK_COUNT);
    return time_point(static_cast<rep>(elapsed) * PRECISION);
}

} // namespace act::os
