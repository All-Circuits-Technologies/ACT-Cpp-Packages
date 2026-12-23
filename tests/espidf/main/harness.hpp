// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file harness.hpp
 * @brief What the checks share: their results, tasks on both cores, and interrupts
 */

#include "freertos/FreeRTOS.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>

namespace act::espidf_tests
{

/** @brief The priority of the tasks of the checks, above the one of app_main */
inline constexpr UBaseType_t TASK_PRIORITY = 5;

/** @brief The stack of the threads of the checks, in bytes */
inline constexpr std::size_t STACK_BYTES = 4096;

/** @brief Print a line on the console, at once */
void Print(std::string_view line);

/**
 * @brief Print the result of a check, and count it
 * @param detail Printed after the name, what was seen
 */
void Report(std::string_view name, bool isPassed, std::string_view detail = {});

/** @brief Get the checks that passed, and those that failed, since the boot */
[[nodiscard]] std::uint32_t PassedNb();
[[nodiscard]] std::uint32_t FailedNb();

/**
 * @brief Run a body in tasks at once, and wait for their end
 *
 * Task 0 runs on core 0, task 1 on core 1, the others on any core. Each receives its number.
 */
void RunInTasks(int tasksNb, const std::function<void(int index)> &body);

/** @brief A function called in an interrupt */
using TickCall = void (*)();

/**
 * @brief Call a function at each tick of a core, in its interrupt. Null stops the calls
 *
 * The tick is an interrupt of each core, at CONFIG_FREERTOS_HZ.
 */
void SetTickCall(BaseType_t core, TickCall call);

/** @brief Wait for a number of ticks */
void SleepTicks(TickType_t ticks);

} // namespace act::espidf_tests
