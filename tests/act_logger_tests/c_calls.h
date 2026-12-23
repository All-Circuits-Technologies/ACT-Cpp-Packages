// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file c_calls.h
 * @brief A component in C that logs, for the tests of logger.h.
 */

#pragma once

#include "act_logger/logger.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /** @brief Give its logger to the component, which only keeps the pointer */
    void c_calls_init(const logger_t *logger);

    /** @brief Write one line per macro, from TRACE to FATAL, each with the four values */
    void c_calls_every_level(int32_t negative, uint32_t large, const char *name, uint32_t padded);

    /** @brief Write a text at the level INFO */
    void c_calls_info_text(const char *text);

    /** @brief Write a text without argument at the level INFO, where a brace is an ordinary
     * character */
    void c_calls_info_braces(void);

    /** @brief Write a line at the level INFO, whose format vsnprintf() refuses after a few
     * characters */
    void c_calls_info_refused(void);

    /** @brief Write a line at a level known at run time */
    void c_calls_log(logger_level_t level, const char *text);

    /**
     * @brief Write a line at the level INFO
     * @param evaluations Increased when the arguments are evaluated
     * @return The characters formatted before the end of the text, -1 when nothing was formatted
     */
    int c_calls_info_count(int *evaluations);

    /** @brief Do what c_calls_info_count() does, at the level DEBUG */
    int c_calls_debug_count(int *evaluations);

    /**
     * @brief Write a line at the level INFO, then one at the level DEBUG
     *
     * Never called: the tests look for their texts in the program.
     */
    void c_calls_markers(int32_t value);

#ifdef __cplusplus
}
#endif
