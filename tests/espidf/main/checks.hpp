// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

/**
 * @file checks.hpp
 * @brief The groups of checks, which report each of their results
 */

namespace act::espidf_tests
{

/** @brief Check act_os: critical section, notification, clock, thread and mutexes */
void CheckOs();

/** @brief Check act_ao, act_stream and act_timer */
void CheckLibs();

/**
 * @brief Start a boot of the run, which goes on across the reboots
 *
 * The state is kept in the memory that a reboot leaves. A boot that continues the run reports how
 * the last one ended: a mistake that asserted or not, or checks that did not end.
 *
 * @return true if the run starts over: the checks run then
 */
bool StartBoot();

/**
 * @brief Go on with the mistakes that must assert, one per boot: each assertion reboots the chip
 *
 * Once every mistake is checked, it prints the summary of the run, and returns.
 */
void RunMistakes();

} // namespace act::espidf_tests
