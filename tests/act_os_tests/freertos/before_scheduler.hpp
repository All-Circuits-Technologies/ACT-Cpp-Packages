// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

namespace act::os
{

/** @brief Use a mutex that a test checks later. Called by main before it starts the scheduler */
void UseMutexBeforeTheScheduler();

} // namespace act::os
