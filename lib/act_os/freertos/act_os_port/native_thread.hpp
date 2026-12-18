// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"
#include "act_os/notification.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <atomic>

namespace act::os
{

/** @brief Static task of the kernel, with its memory except the stack */
struct NativeThread
{
    StaticTask_t control{};

    /** @brief What the task runs */
    foundation::PointerCallback<> body;

    /** @brief Notified by the task when its body has returned */
    Notification ended;

    /** @brief Set by the task itself, which may run before its creation returns. Null otherwise */
    std::atomic<TaskHandle_t> task = nullptr;

    std::atomic<bool> isStarted = false;

    /** @brief Whether a task is joining this one */
    std::atomic<bool> isJoining = false;
};

} // namespace act::os
