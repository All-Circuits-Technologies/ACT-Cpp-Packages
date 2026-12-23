// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "freertos/FreeRTOS.h" // IWYU pragma: export

/** @brief The assertion of the kernel: the assert() of ESP-IDF, which sdkconfig keeps or drops */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage): an assertion gives the file and the line
#define ACT_OS_ASSERT(condition) configASSERT(condition)
