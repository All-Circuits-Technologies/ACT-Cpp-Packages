// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file assert.hpp
 * @brief ACT_OS_ASSERT(condition): the assertion of the port, for the checks of a library
 *
 * It is `assert()` on Linux, and `configASSERT` under FreeRTOS: the handler of the project then
 * gets the failure, and nothing of the C library is pulled, its heap neither. Its condition is
 * not evaluated where the port drops it, with `NDEBUG` or without a `configASSERT`.
 *
 * Write a message in it as in `assert()`: `ACT_OS_ASSERT(isOk && "what was expected")`.
 */

#include "act_os_port/native_assert.hpp" // IWYU pragma: export
