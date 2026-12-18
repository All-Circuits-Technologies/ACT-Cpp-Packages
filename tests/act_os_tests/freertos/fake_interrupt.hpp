// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "FreeRTOS.h"
#include "task.h"

#include <signal.h> // NOLINT(modernize-deprecated-headers,hicpp-deprecated-headers): of POSIX

namespace act::os
{

/** @brief The task that plays an interrupt, as long as it is in its body */
struct FakeInterrupt
{
    bool isRunning = false;
    TaskHandle_t task = nullptr;
};

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): read by the kernel
extern constinit FakeInterrupt FAKE_INTERRUPT;

/** @brief Tell if the tick is masked: it is a signal of the POSIX port, which a critical section
 * blocks */
inline bool IsTickMasked()
{
    sigset_t blocked;
    pthread_sigmask(SIG_BLOCK, nullptr, &blocked);
    return sigismember(&blocked, SIGALRM) == 1;
}

/**
 * @brief Run a body as an interrupt would
 *
 * Meanwhile, xPortIsInsideInterrupt() is true in the calling task, and no tick comes: the POSIX
 * port of the kernel masks nothing in an interrupt, since a signal handler is already masked.
 *
 * It can be called before the scheduler starts.
 */
template <typename TBody>
void RunAsInterrupt(const TBody &body)
{
    taskENTER_CRITICAL();
    const FakeInterrupt previous = FAKE_INTERRUPT;
    FAKE_INTERRUPT = {.isRunning = true, .task = xTaskGetCurrentTaskHandle()};
    body();
    FAKE_INTERRUPT = previous;
    taskEXIT_CRITICAL();
}

} // namespace act::os
