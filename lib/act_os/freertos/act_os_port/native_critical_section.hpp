// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "FreeRTOS.h"

namespace act::os
{

/** @brief State of a critical section, only touched by the one that holds it */
struct NativeCriticalSection
{
    static constexpr bool CAN_ALLOCATE = false;

    bool isHeld = false;

    /** @brief What was masked before, when the kernel does not count the critical sections */
    UBaseType_t savedMask = 0;
};

} // namespace act::os
