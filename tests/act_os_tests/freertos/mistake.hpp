// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <span>
#include <string_view>

namespace act::os
{

/** @brief A mistake, and the name that CTest gives to it */
struct Mistake
{
    std::string_view name;
    void (*make)();
};

/** @brief Get the mistakes made in a task. Each program of mistakes defines its own */
std::span<const Mistake> Mistakes();

/** @brief Get those made before the scheduler starts. Each program of mistakes defines its own */
std::span<const Mistake> EarlyMistakes();

} // namespace act::os
