// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <mutex>

namespace act::os
{

/** @brief Recursive mutex of the standard library */
using NativeRecursiveMutex = std::recursive_mutex;

} // namespace act::os
