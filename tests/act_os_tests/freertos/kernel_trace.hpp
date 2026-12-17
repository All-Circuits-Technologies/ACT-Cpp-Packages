// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <atomic>

namespace act::os
{

/** @brief Pause of the kernel just before it wakes a task that waits for a notification */
struct WakePause
{
    /** @brief Set by a test, for the next wake only */
    std::atomic<bool> isArmed = false;

    /** @brief Set when the pause starts. It then lasts several ticks */
    std::atomic<bool> isReached = false;
};

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): read by the kernel
extern constinit WakePause WAKE_PAUSE;

} // namespace act::os
