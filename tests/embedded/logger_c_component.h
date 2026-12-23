// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file logger_c_component.h
 * @brief The component in C of logger_c_image.cpp
 */

#pragma once

#include "act_logger/logger.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** @brief Give its logger to the component, which only keeps the pointer */
    void component_init(const logger_t *logger);

    /** @brief Write a line that is kept, and one below the minimum level of the build */
    void component_run(void);

#ifdef __cplusplus
}
#endif
