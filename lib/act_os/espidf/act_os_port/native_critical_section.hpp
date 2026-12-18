// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/kernel.hpp"

#include <atomic>

namespace act::os
{

/** @brief Spinlock of the kernel, with the core that holds it */
struct NativeCriticalSection
{
    /** @brief ESP-IDF always has its heap, which is safe from every task */
    static constexpr bool CAN_ALLOCATE = true;

    /** @brief The holder when the section is free */
    static constexpr BaseType_t NO_CORE = -1;

    portMUX_TYPE spinlock = portMUX_INITIALIZER_UNLOCKED;

    /**
     * @brief The core that holds it, NO_CORE if none
     *
     * Written by the holder only. Atomic, as a caller that gives it back without holding it reads
     * it while another core may write it.
     */
    std::atomic<BaseType_t> holder = NO_CORE;
};

} // namespace act::os
