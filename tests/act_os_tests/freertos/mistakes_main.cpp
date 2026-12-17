// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file mistakes_main.cpp
 * @brief Makes the mistake given as argument, which must stop the program on an assertion
 */

#include "mistake.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <csignal>
#include <cstdlib>
#include <span>
#include <string_view>

namespace
{

/** @brief Make the mistake of a name, if the list has it */
void Make(std::span<const act::os::Mistake> mistakes, std::string_view name)
{
    for (const act::os::Mistake &mistake : mistakes)
    {
        if (mistake.name == name)
        {
            mistake.make();
        }
    }
}

void RunTask(void *name)
{
    Make(act::os::Mistakes(), static_cast<const char *>(name));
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

    Make(act::os::EarlyMistakes(), args.back());

    static StaticTask_t CONTROL;
    static std::array<StackType_t, configMINIMAL_STACK_SIZE> STACK;
    xTaskCreateStatic(&RunTask, "mistake", STACK.size(), args.back(), 1, STACK.data(), &CONTROL);
    vTaskStartScheduler();

    return 0;
}
