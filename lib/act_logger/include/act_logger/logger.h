// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file logger.h
 * @brief Logging from C, through the loggers of the C++ part of the program
 *
 * The C++ part owns the loggers. It gives a component in C the handle of one, that toHandle() gets
 * from a Logger, and the component keeps the pointer. Its lines have the path, the levels, the
 * layouts and the outputs of this logger.
 */

#pragma once

#ifndef ACT_LOG_MIN_LEVEL
#error "ACT_LOG_MIN_LEVEL is not defined: link the CMake target act_logger"
#endif

#ifdef __cplusplus
extern "C"
{
#endif

// NOLINTBEGIN(modernize-use-using,cppcoreguidelines-macro-usage): this part is for C too

// What LOGGER_LEVEL_MIN is, for each value of ACT_LOG_MIN_LEVEL
#define LOGGER_MIN_LEVEL_TRACE LOGGER_LEVEL_TRACE
#define LOGGER_MIN_LEVEL_DEBG LOGGER_LEVEL_DEBUG
#define LOGGER_MIN_LEVEL_INFO LOGGER_LEVEL_INFO
#define LOGGER_MIN_LEVEL_WARNING LOGGER_LEVEL_WARNING
#define LOGGER_MIN_LEVEL_ERR LOGGER_LEVEL_ERROR
#define LOGGER_MIN_LEVEL_FATAL LOGGER_LEVEL_FATAL
#define LOGGER_MIN_LEVEL_NONE LOGGER_LEVEL_NONE
#define LOGGER_MIN_LEVEL_JOIN(level) LOGGER_MIN_LEVEL_##level
#define LOGGER_MIN_LEVEL_OF(level) LOGGER_MIN_LEVEL_JOIN(level)

    /** @brief The level of a line, with the values of LogsLevel::Enum */
    typedef enum
    {
        LOGGER_LEVEL_TRACE = 0,
        LOGGER_LEVEL_DEBUG = 1,
        LOGGER_LEVEL_INFO = 2,
        LOGGER_LEVEL_WARNING = 3,
        LOGGER_LEVEL_ERROR = 4,
        LOGGER_LEVEL_FATAL = 5,
        /** @brief Not the level of a line: nothing is written for it */
        LOGGER_LEVEL_NONE = 6,
        /** @brief The minimum level of the build: below it, the macros leave nothing in the binary
         */
        LOGGER_LEVEL_MIN = LOGGER_MIN_LEVEL_OF(ACT_LOG_MIN_LEVEL)
    } logger_level_t;

    /** @brief A Logger, seen from C: only a pointer to it is used, valid as long as the Logger */
    typedef struct logger_handle logger_t;

// The compiler checks the format against the arguments
#ifdef __GNUC__
#define LOGGER_CHECKED_AS_PRINTF __attribute__((__format__(__printf__, 3, 4)))
#else
#define LOGGER_CHECKED_AS_PRINTF
#endif

    /**
     * @brief Write a line from a printf format, if its level is on
     *
     * The macros below call it. When called with a level below the minimum of the build, it writes
     * nothing, but its code and its text stay in the binary.
     *
     * The message is formatted by vsnprintf(), on the stack. It holds ACT_LOG_MESSAGE_LENGTH
     * characters with both text engines: a longer one is cut, and ends with `...`. It is empty when
     * vsnprintf() refuses the format.
     *
     * @warning Never call it from an interrupt or a critical section: it takes a mutex.
     * @param logger Who logs it; never null: do not log before the component is given one
     * @param level Its level; nothing is written for LOGGER_LEVEL_NONE
     * @param format The format, followed by its arguments; the README of act_logger lists those
     * that newlib-nano does not know
     */
    void logger_log(const logger_t *logger, logger_level_t level, const char *format, ...)
        LOGGER_CHECKED_AS_PRINTF;

#undef LOGGER_CHECKED_AS_PRINTF

/**
 * @brief Call logger_log(), if the build keeps the level
 *
 * The test is on a constant: without optimisation too, the compiler checks the format, then leaves
 * out the call and its text. The arguments are then not evaluated.
 */
#define LOGGER_LOG_IF_KEPT(logger, level, ...)                                                     \
    do                                                                                             \
    {                                                                                              \
        if ((level) >= LOGGER_LEVEL_MIN)                                                           \
        {                                                                                          \
            logger_log((logger), (level), __VA_ARGS__);                                            \
        }                                                                                          \
    } while (0)

// One per level, as LOGGER_INFO(logger, "v %d", value). When only the level of the logger is off,
// the arguments are evaluated, but not formatted

/** @brief Write a line at the level TRACE from a printf format, see logger_log() */
#define LOGGER_TRACE(logger, ...) LOGGER_LOG_IF_KEPT(logger, LOGGER_LEVEL_TRACE, __VA_ARGS__)

/** @brief Write a line at the level DEBUG from a printf format, see logger_log() */
#define LOGGER_DEBUG(logger, ...) LOGGER_LOG_IF_KEPT(logger, LOGGER_LEVEL_DEBUG, __VA_ARGS__)

/** @brief Write a line at the level INFO from a printf format, see logger_log() */
#define LOGGER_INFO(logger, ...) LOGGER_LOG_IF_KEPT(logger, LOGGER_LEVEL_INFO, __VA_ARGS__)

/** @brief Write a line at the level WARNING from a printf format, see logger_log() */
#define LOGGER_WARNING(logger, ...) LOGGER_LOG_IF_KEPT(logger, LOGGER_LEVEL_WARNING, __VA_ARGS__)

/** @brief Write a line at the level ERROR from a printf format, see logger_log() */
#define LOGGER_ERROR(logger, ...) LOGGER_LOG_IF_KEPT(logger, LOGGER_LEVEL_ERROR, __VA_ARGS__)

/** @brief Write a line at the level FATAL from a printf format, see logger_log(); the program goes
 *         on */
#define LOGGER_FATAL(logger, ...) LOGGER_LOG_IF_KEPT(logger, LOGGER_LEVEL_FATAL, __VA_ARGS__)

    // NOLINTEND(modernize-use-using,cppcoreguidelines-macro-usage)

#ifdef __cplusplus
}

namespace act::logger
{

class Logger;

/**
 * @brief Get the handle of a logger, for a component in C
 * @param logger The logger; must outlive the use of the handle
 * @return The handle, which is the address of the logger
 */
[[nodiscard]] inline const logger_t *toHandle(const Logger &logger) noexcept
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): C only holds the pointer
    return reinterpret_cast<const logger_t *>(&logger);
}

/** @brief A temporary logger would be gone before the use of its handle */
const logger_t *toHandle(const Logger &&logger) = delete;

} // namespace act::logger
#endif
