// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "fake_interrupt.hpp"

#include "FreeRTOS.h"
#include "task.h"

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): read by the kernel
constinit act::os::FakeInterrupt act::os::FAKE_INTERRUPT;

// The task is compared because this port switches at once when an interrupt asks for it, and not at
// its end: the task it switches to is not in the interrupt
BaseType_t xPortIsInsideInterrupt()
{
    const act::os::FakeInterrupt &interrupt = act::os::FAKE_INTERRUPT;
    return interrupt.isRunning && interrupt.task == xTaskGetCurrentTaskHandle() ? pdTRUE : pdFALSE;
}
