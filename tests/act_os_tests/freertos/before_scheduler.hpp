// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

namespace act::os
{

/**
 * @brief Use what a test checks later. Called by main before it starts the scheduler
 *
 * Each test program defines its own.
 */
void UseBeforeTheScheduler();

} // namespace act::os
