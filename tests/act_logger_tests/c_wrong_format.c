// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file c_wrong_format.c
 * @brief A line in C that must not build, though it is below the minimum level of the build.
 */

#include "act_logger/logger.h"

void c_wrong_format(const logger_t *logger);

void c_wrong_format(const logger_t *logger)
{
    LOGGER_DEBUG(logger, "%d", "text");
}
