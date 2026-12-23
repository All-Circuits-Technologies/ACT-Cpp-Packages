// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file c_calls.c
 * @brief A component in C that logs, for the tests of logger.h.
 */

#include "c_calls.h"

#include "act_logger/logger.h"

#include <inttypes.h>
#include <stdint.h>
#include <wchar.h>

static const logger_t *c_calls_logger;

/** @brief Tell that an argument is evaluated, and give it */
static int c_calls_evaluate(int *evaluations)
{
    ++*evaluations;
    return *evaluations;
}

void c_calls_init(const logger_t *logger)
{
    c_calls_logger = logger;
}

void c_calls_every_level(int32_t negative, uint32_t large, const char *name, uint32_t padded)
{
#define FORMAT "%" PRId32 " %" PRIu32 " %s 0x%08" PRIx32
    LOGGER_TRACE(c_calls_logger, FORMAT, negative, large, name, padded);
    LOGGER_DEBUG(c_calls_logger, FORMAT, negative, large, name, padded);
    LOGGER_INFO(c_calls_logger, FORMAT, negative, large, name, padded);
    LOGGER_WARNING(c_calls_logger, FORMAT, negative, large, name, padded);
    LOGGER_ERROR(c_calls_logger, FORMAT, negative, large, name, padded);
    LOGGER_FATAL(c_calls_logger, FORMAT, negative, large, name, padded);
#undef FORMAT
}

void c_calls_info_text(const char *text)
{
    LOGGER_INFO(c_calls_logger, "%s", text);
}

void c_calls_info_braces(void)
{
    LOGGER_INFO(c_calls_logger, "{} {:d} 100%%");
}

void c_calls_info_refused(void)
{
    // The locale "C" has no character for it
    static const wchar_t REFUSED[] = {0x20AC, 0};

    LOGGER_INFO(c_calls_logger, "before %ls", REFUSED);
}

void c_calls_log(logger_level_t level, const char *text)
{
    logger_log(c_calls_logger, level, "%s", text);
}

int c_calls_info_count(int *evaluations)
{
    int formatted = -1;

    LOGGER_INFO(c_calls_logger, "%d%n", c_calls_evaluate(evaluations), &formatted);
    return formatted;
}

int c_calls_debug_count(int *evaluations)
{
    int formatted = -1;

    LOGGER_DEBUG(c_calls_logger, "%d%n", c_calls_evaluate(evaluations), &formatted);
    return formatted;
}

void c_calls_markers(int32_t value)
{
    LOGGER_INFO(c_calls_logger, "KEPT in C %" PRId32, value);
    LOGGER_DEBUG(c_calls_logger, "DROPPED in C %" PRId32, value);
}
