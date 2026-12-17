// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <mutex>

namespace act::os
{

/** @brief Mutex of the standard library */
using NativeMutex = std::mutex;

} // namespace act::os
