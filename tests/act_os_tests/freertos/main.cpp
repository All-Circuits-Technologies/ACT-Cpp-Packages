// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file main.cpp
 * @brief Runs GoogleTest in a task of FreeRTOS
 */

#include "before_scheduler.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace
{

/** @brief Below the highest, for a test to create a task that preempts it */
constexpr UBaseType_t TESTS_PRIORITY = 2;

void RunTests(void *result)
{
    *static_cast<int *>(result) = RUN_ALL_TESTS();
    vTaskEndScheduler();
}

} // namespace

int main(int argc, char **argv)
{
    testing::InitGoogleMock(&argc, argv);

    act::os::UseMutexBeforeTheScheduler();

    int result = 1;
    static StaticTask_t CONTROL;
    static std::array<StackType_t, configMINIMAL_STACK_SIZE> STACK;
    xTaskCreateStatic(&RunTests,
                      "tests",
                      STACK.size(),
                      &result,
                      TESTS_PRIORITY,
                      STACK.data(),
                      &CONTROL);
    vTaskStartScheduler();

    return result;
}
