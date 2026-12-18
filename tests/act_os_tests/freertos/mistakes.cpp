// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes.cpp
 * @brief Makes the mistake given as argument in a task, which must stop the program on an assertion
 */

#include "act_os/mutex.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <csignal>
#include <cstdlib>
#include <span>
#include <string_view>

namespace
{

void MakeMistake(void *name)
{
    const std::string_view mistake = static_cast<const char *>(name);
    act::os::Mutex mutex;
    if (mistake == "double_lock")
    {
        mutex.lock();
        mutex.lock();
    }
    else if (mistake == "double_unlock")
    {
        mutex.lock();
        mutex.unlock();
        mutex.unlock();
    }
    else if (mistake == "unlock_never_locked")
    {
        mutex.unlock();
    }
    vTaskEndScheduler();
}

} // namespace

int main(int argc, char **argv)
{
    const std::span args(argv, argc);
    if (args.size() != 2)
    {
        return EXIT_FAILURE;
    }

    // CTest takes a program killed by a signal for a failure, whatever it printed
    static_cast<void>(std::signal(SIGABRT, [](int /*signal*/) { std::_Exit(EXIT_FAILURE); }));

    static StaticTask_t CONTROL;
    static std::array<StackType_t, configMINIMAL_STACK_SIZE> STACK;
    xTaskCreateStatic(&MakeMistake,
                      "mistake",
                      STACK.size(),
                      args.back(),
                      1,
                      STACK.data(),
                      &CONTROL);
    vTaskStartScheduler();

    return 0;
}
