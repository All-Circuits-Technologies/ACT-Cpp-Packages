// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <concepts>

namespace act::logger
{

/**
 * @brief Call the code of the project, which must not throw with this engine
 * @param function What to call
 */
template <std::invocable TFunction>
void callGuarded(const TFunction &function) noexcept
{
    function();
}

} // namespace act::logger
