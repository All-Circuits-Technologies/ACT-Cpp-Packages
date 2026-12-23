// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

// Alone in its file, so that a program that logs from C only is the one that links vsnprintf()

#include "act_logger/logger.h"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace act::logger
{

/** @brief Writes the lines of C, already formatted, for logger_log() */
class CLineWriter
{
  public:
    /** @brief Write a message whose level was checked, without a copy of it */
    static void Write(const Logger &logger,
                      foundation::LogsLevel::Enum level,
                      std::string_view message)
    {
        logger.write(level, message);
    }
};

namespace
{

    using foundation::LogsLevel;

    /** @brief What ends a cut message, as with the fixed engine */
    constexpr std::string_view C_CUT_MARK{"..."};

    static_assert(MESSAGE_LENGTH >= C_CUT_MARK.size());

    /** @brief Tell if a level of C has the value of one of C++ */
    constexpr bool IsSame(logger_level_t level, LogsLevel::Enum other)
    {
        return static_cast<int>(level) == static_cast<int>(other);
    }

    static_assert(IsSame(LOGGER_LEVEL_TRACE, LogsLevel::TRACE) &&
                  IsSame(LOGGER_LEVEL_DEBUG, LogsLevel::DEBG) &&
                  IsSame(LOGGER_LEVEL_INFO, LogsLevel::INFO) &&
                  IsSame(LOGGER_LEVEL_WARNING, LogsLevel::WARNING) &&
                  IsSame(LOGGER_LEVEL_ERROR, LogsLevel::ERR) &&
                  IsSame(LOGGER_LEVEL_FATAL, LogsLevel::FATAL) &&
                  IsSame(LOGGER_LEVEL_NONE, LogsLevel::NONE) &&
                  IsSame(LOGGER_LEVEL_MIN, MIN_LEVEL));

} // namespace
} // namespace act::logger

void logger_log(const logger_t *logger, logger_level_t level, const char *format, ...)
{
    using act::logger::C_CUT_MARK;
    using act::logger::MESSAGE_LENGTH;

    assert(logger != nullptr);
    assert(format != nullptr);

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): what toHandle() did
    const auto &target = *reinterpret_cast<const act::logger::Logger *>(logger);
    const auto lineLevel = static_cast<act::foundation::LogsLevel::Enum>(level);
    if (!target.wouldBeLogged(lineLevel))
    {
        return;
    }

    // One more, for the null character of vsnprintf()
    std::array<char, MESSAGE_LENGTH + 1> message{};
    std::va_list args; // NOLINT(cppcoreguidelines-pro-type-vararg,hicpp-vararg): a function for C
    va_start(args, format);
    const int written = std::vsnprintf(message.data(), message.size(), format, args);
    va_end(args);

    // Negative when the format is refused: what was written before is dropped
    std::size_t length = written < 0 ? 0 : static_cast<std::size_t>(written);
    if (length > MESSAGE_LENGTH)
    {
        length = MESSAGE_LENGTH;
        std::ranges::copy(C_CUT_MARK,
                          std::next(message.begin(), MESSAGE_LENGTH - C_CUT_MARK.size()));
    }
    act::logger::CLineWriter::Write(target, lineLevel, {message.data(), length});
}
