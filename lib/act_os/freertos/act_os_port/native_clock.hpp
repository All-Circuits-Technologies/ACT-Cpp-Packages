// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "FreeRTOS.h"

#include <chrono>

static_assert(std::chrono::microseconds(std::chrono::seconds(1)) % configTICK_RATE_HZ ==
                  std::chrono::microseconds::zero(),
              "act_os counts the ticks in microseconds: configTICK_RATE_HZ must divide 1000000");

namespace act::os
{

/** @brief What the tick count of the kernel gives */
struct NativeClock
{
    static constexpr std::chrono::microseconds PRECISION =
        std::chrono::microseconds(std::chrono::seconds(1)) / configTICK_RATE_HZ;
};

} // namespace act::os
