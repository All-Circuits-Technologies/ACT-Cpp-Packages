// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/native_mutex.hpp"

namespace act::os
{

/** @brief Recursive mutex of the kernel. It has the memory and the life of the other one */
struct NativeRecursiveMutex : NativeMutex
{
};

} // namespace act::os
