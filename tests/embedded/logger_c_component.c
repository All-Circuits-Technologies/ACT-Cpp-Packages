// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file logger_c_component.c
 * @brief The component in C of logger_c_image.cpp
 */

#include "logger_c_component.h"

#include "act_logger/logger.h"

static const logger_t *component_logger;

/** @brief Volatile, so that the compiler keeps the formats */
static volatile int component_counter;

void component_init(const logger_t *logger)
{
    component_logger = logger;
}

void component_run(void)
{
    component_counter = component_counter + 1;
    LOGGER_INFO(component_logger, "KEPT %d %s", component_counter, "mm");
    LOGGER_DEBUG(component_logger, "DROPPED %d %s", component_counter, "mm");
}
