// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <atomic>
#include <mutex>

namespace act::os
{

/**
 * @brief Critical section made of a mutex, since nothing runs in an interrupt
 *
 * The holder turns into an assertion what std::mutex leaves undefined: taking it twice in the same
 * thread, giving it back without holding it. It is kept with NDEBUG too, so the layout is the same
 * in every translation unit.
 */
struct NativeCriticalSection
{
    static constexpr bool CAN_ALLOCATE = true;

    /** @brief The mutex itself */
    std::mutex mutex;

    /** @brief A mark of the thread that holds the section, nullptr when it is free */
    std::atomic<const void *> holder{nullptr};
};

} // namespace act::os
