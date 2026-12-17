// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file double_lock.cpp
 * @brief Takes a mutex twice in the same task, which must stop the program on an assertion
 */

#include "act_os/mutex.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <csignal>
#include <cstdlib>

namespace
{

void LockTwice(void * /*parameters*/)
{
    act::os::Mutex mutex;
    mutex.lock();
    mutex.lock();
}

} // namespace

int main()
{
    // CTest takes a program killed by a signal for a failure, whatever it printed
    static_cast<void>(std::signal(SIGABRT, [](int /*signal*/) { std::_Exit(EXIT_FAILURE); }));

    static StaticTask_t CONTROL;
    static std::array<StackType_t, configMINIMAL_STACK_SIZE> STACK;
    xTaskCreateStatic(&LockTwice, "twice", STACK.size(), nullptr, 1, STACK.data(), &CONTROL);
    vTaskStartScheduler();

    return 0;
}
