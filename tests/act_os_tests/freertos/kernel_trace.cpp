// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "kernel_trace.hpp"

#include "FreeRTOS.h"

#include <chrono>

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): used by the kernel
int deletedMutexesNb = 0;

int isInterruptTooUrgent = 0;

int schedulerSuspensionsNb = 0;

constinit act::os::WakePause act::os::WAKE_PAUSE;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void PauseBeforeWake()
{
    constexpr std::chrono::milliseconds pause(10);

    if (act::os::WAKE_PAUSE.isArmed.exchange(false))
    {
        act::os::WAKE_PAUSE.isReached = true;
        // Not a sleep, which the signal of the tick would end
        const auto end = std::chrono::steady_clock::now() + pause;
        while (std::chrono::steady_clock::now() < end)
        {
        }
    }
}
