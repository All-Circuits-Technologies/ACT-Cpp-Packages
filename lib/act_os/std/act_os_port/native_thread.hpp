// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <atomic>
#include <optional>
#include <thread>

namespace act::os
{

/** @brief Thread of the standard library */
struct NativeThread
{
    /** @brief Empty when there is no thread. Only touched by those who start and join it */
    std::optional<std::thread> thread;

    /** @brief The same, for the thread itself too */
    std::atomic<bool> isStarted = false;

    /** @brief Whether a thread is joining this one */
    std::atomic<bool> isJoining = false;
};

} // namespace act::os
