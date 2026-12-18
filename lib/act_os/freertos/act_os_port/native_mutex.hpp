// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "FreeRTOS.h"
#include "semphr.h"

namespace act::os
{

/** @brief Mutex of the kernel, with its memory. It is created at its first use */
struct NativeMutex
{
    constexpr NativeMutex() = default;

    NativeMutex(const NativeMutex &) = delete;
    NativeMutex &operator=(const NativeMutex &) = delete;

    ~NativeMutex();

    /** @brief Null until the mutex is created in the storage */
    SemaphoreHandle_t handle = nullptr;
    StaticSemaphore_t storage{};
};

} // namespace act::os
