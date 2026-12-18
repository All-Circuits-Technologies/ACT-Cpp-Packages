// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <chrono>

namespace act::os
{

/** @brief What the clock of the standard library gives: nanoseconds, cut to microseconds */
struct NativeClock
{
    static constexpr std::chrono::microseconds PRECISION{1};
};

} // namespace act::os
