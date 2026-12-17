// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file refusals.cpp
 * @brief Builds as it is, and not with one of the mistakes that the tests of the build define
 */

#ifdef WITH_TWO_CORES
#define configNUMBER_OF_CORES 2
#endif

#include "act_os/thread.hpp"

#include "kernel_state.hpp"

#include "FreeRTOS.h"

namespace act::os
{

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the memory of a task
static ThreadStack<sizeof(StackType_t) * configMINIMAL_STACK_SIZE> STACK;

/** @brief Start a thread with the config and the body that the mistakes change */
void Start(Thread &thread, int &first, [[maybe_unused]] int &second)
{
    const ThreadConfig config{
        .name = "name",
#ifndef WITHOUT_PRIORITY
        .priority = 1,
#endif
#ifndef WITHOUT_STACK
        .stack = STACK,
#endif
    };
#ifdef WITH_TWO_POINTERS
    thread.start(config, [&first, &second]() { first = second; });
#else
    thread.start(config, [&first]() { ++first; });
#endif
}

} // namespace act::os
