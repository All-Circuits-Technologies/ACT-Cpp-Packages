// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

namespace act::os
{

/**
 * @brief Recursive mutex of the standard library, with the thread that holds it
 *
 * The holder turns into an assertion what std::recursive_mutex leaves undefined: giving it back
 * without holding it, or more times than taken. It is kept with NDEBUG too, so the layout is the
 * same in every translation unit.
 */
struct NativeRecursiveMutex
{
    /** @brief The mutex itself */
    std::recursive_mutex mutex;

    /** @brief A mark of the thread that holds the mutex, nullptr when it is free */
    std::atomic<const void *> holder{nullptr};

    /** @brief How many times the holder took it, only read and written by the holder */
    std::uint32_t depth{0};
};

} // namespace act::os
