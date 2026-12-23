// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os_port/thread_stack.hpp" // IWYU pragma: export

namespace act::os
{

/** @brief What a thread is started with. It does not build without a priority and a stack */
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init,hicpp-member-init): which is the intent
struct ThreadConfig
{
    /**
     * @brief Name for the debugger, which a null pointer leaves empty
     *
     * The kernel keeps its first configMAX_TASK_NAME_LEN - 1 characters.
     */
    const char *name = "";

    /** @brief From 1 to configMAX_PRIORITIES - 1, which is the most urgent */
    ThreadPriority priority;

    /** @brief A ThreadStack of configMINIMAL_STACK_SIZE words at least */
    ThreadStackRef stack;
};

} // namespace act::os
