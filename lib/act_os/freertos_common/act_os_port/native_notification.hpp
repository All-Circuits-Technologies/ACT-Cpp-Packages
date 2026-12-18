// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/critical_section.hpp"
#include "act_os_port/kernel.hpp"

#include <cstdint>

namespace act::os
{

/** @brief Flag, with the task to wake when it is set. All are under the critical section */
struct NativeNotification
{
    CriticalSection section;

    /** @brief Whether a notification waits for a task */
    bool isPending = false;

    /** @brief The task that waits, null if none */
    TaskHandle_t waiter = nullptr;

    /**
     * @brief The gives to the waiter that notifiers announced and it has not received yet
     *
     * A notifier reads the waiter in the section, but gives outside. The waiter receives every
     * give announced before its wait returns: no notifier then holds it, and it can end.
     */
    std::uint32_t announcedNb = 0;
};

} // namespace act::os
