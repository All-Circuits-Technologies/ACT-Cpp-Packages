// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

namespace act::os
{

/** @brief What a thread is started with */
struct ThreadConfig
{
    /**
     * @brief Name for the tools that list the threads, which a null pointer leaves empty
     *
     * The OS keeps its first 15 characters.
     */
    const char *name = "";
};

} // namespace act::os
