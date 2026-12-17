// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <mutex>

namespace act::os
{

/** @brief Critical section made of a mutex, since nothing runs in an interrupt */
struct NativeCriticalSection
{
    static constexpr bool CAN_ALLOCATE = true;

    std::mutex mutex;
};

} // namespace act::os
