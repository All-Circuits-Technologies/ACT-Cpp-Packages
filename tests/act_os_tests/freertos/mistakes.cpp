// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes.cpp
 * @brief Makes the mistake given as argument in a task, which must stop the program on an assertion
 */

#include "act_os/assert.hpp"
#include "act_os/mutex.hpp"
#include "act_os/recursive_mutex.hpp"

#include "test_threads.hpp"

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
    act::os::RecursiveMutex recursiveMutex;
    if (mistake == "assert_fails")
    {
        const bool isWrong = false;
        ACT_OS_ASSERT(isWrong && "an assertion of the port");
    }
    else if (mistake == "double_lock")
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
    else if (mistake == "recursive_unlock_too_many")
    {
        recursiveMutex.lock();
        recursiveMutex.unlock();
        recursiveMutex.unlock();
    }
    else if (mistake == "recursive_unlock_never_locked")
    {
        recursiveMutex.unlock();
    }
    else if (mistake == "recursive_unlock_by_another")
    {
        act::os::RunInThreads(1, [&recursiveMutex]() { recursiveMutex.lock(); });
        recursiveMutex.unlock();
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
