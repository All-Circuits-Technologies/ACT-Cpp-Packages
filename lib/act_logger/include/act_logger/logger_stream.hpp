// SPDX-FileCopyrightText: 2025 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/text.hpp"

#include <iosfwd>
#include <optional>

/**
 * @brief Put a function in the code of its caller, even when the compiler optimises for size
 *
 * Else a line that is dropped could leave its text in the binary. GCC and Clang follow it, another
 * compiler ignores it.
 */
#define ACT_LOG_ALWAYS_INLINE [[gnu::always_inline]] inline

namespace act::logger
{

class Logger;

/** @brief A text engine that writes in a standard stream */
template <typename TText>
concept HasStream = requires(TText &text) { text.getStream(); };

/**
 * @brief A line written with `<<`, logged when the object is destroyed
 *
 * The level is checked once, when it is built. When it is off, the values are not formatted.
 *
 * @note Keep it with `auto stream = logger.infoStream();`: below the minimum level of the build,
 *       the type is NullLoggerStream.
 */
class LoggerStream
{
    /* ## Constructors */
  public:
    /**
     * @brief Start a line
     * @param logger Who logs it; must outlive the stream
     * @param level The level of the line
     */
    LoggerStream(const Logger &logger, foundation::LogsLevel::Enum level);

    /** @brief Log the line, unless it is empty */
    ~LoggerStream();

    LoggerStream(const LoggerStream &) = delete;
    LoggerStream(LoggerStream &&) = delete;
    LoggerStream &operator=(const LoggerStream &) = delete;
    LoggerStream &operator=(LoggerStream &&) = delete;

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Add a value at the end of the line
     * @param value The value, of any type that MessageText writes
     * @return This stream
     */
    template <Loggable T>
    LoggerStream &operator<<(const T &value)
    {
        if (m_isOn && m_text)
        {
            m_text->append(value);
        }
        return *this;
    }

    /**
     * @brief Apply a manipulator that is a template, such as std::endl
     * @note Only with the std engine.
     * @param manipulator The manipulator
     * @return This stream
     */
    template <HasStream TText = MessageText>
    LoggerStream &operator<<(std::ostream &(*manipulator)(std::ostream &))
    {
        if (m_isOn && m_text)
        {
            TText &text = *m_text;
            text.append(manipulator);
        }
        return *this;
    }

    /**
     * @brief Get the standard stream the line is written to
     * @note Only with the std engine.
     * @return The stream; when the level is off, what it receives is lost
     */
    template <HasStream TText = MessageText>
    [[nodiscard]] auto &getStream()
    {
        if (!m_text)
        {
            m_text.emplace();
        }
        TText &text = *m_text;
        return text.getStream();
    }

    /* ## Data members */
  private:
    /** @brief Who logs the line */
    const Logger &m_logger;

    /** @brief The level of the line */
    foundation::LogsLevel::Enum m_level;

    /** @brief True when the line is to be logged */
    bool m_isOn;

    /** @brief The line; built when the level is on, or when getStream() is called */
    std::optional<MessageText> m_text;
};

/**
 * @brief Takes the place of LoggerStream below the minimum level of the build: it logs nothing
 *
 * What builds with one builds with the other.
 */
class NullLoggerStream
{
    /* ## Constructors */
  public:
    /** @brief Build it as a LoggerStream is */
    ACT_LOG_ALWAYS_INLINE NullLoggerStream(const Logger & /*logger*/,
                                           foundation::LogsLevel::Enum /*level*/)
    {
    }

    ~NullLoggerStream() = default;

    NullLoggerStream(const NullLoggerStream &) = delete;
    NullLoggerStream(NullLoggerStream &&) = delete;
    NullLoggerStream &operator=(const NullLoggerStream &) = delete;
    NullLoggerStream &operator=(NullLoggerStream &&) = delete;

    /* ## Methods (members, then non-members) */
  public:
    /** @brief Ignore a value */
    template <Loggable T>
    ACT_LOG_ALWAYS_INLINE NullLoggerStream &operator<<(const T &value)
    {
        // Never run, but compiled: a value that LoggerStream cannot write must not build here
        if (IS_ON)
        {
            m_text->append(value);
        }
        return *this;
    }

    /** @brief Ignore a manipulator that is a template, such as std::endl */
    template <HasStream TText = MessageText>
    ACT_LOG_ALWAYS_INLINE NullLoggerStream &operator<<(
        std::ostream &(* /*manipulator*/)(std::ostream &))
    {
        return *this;
    }

    /** @brief Get a stream that can be used, and whose text is lost */
    template <HasStream TText = MessageText>
    [[nodiscard]] auto &getStream()
    {
        if (!m_text)
        {
            m_text.emplace();
        }
        TText &text = *m_text;
        return text.getStream();
    }

    /* ## Data members */
  private:
    /** @brief It logs nothing */
    static constexpr bool IS_ON = false;

    /** @brief Only built if getStream() is called */
    std::optional<MessageText> m_text;
};

} // namespace act::logger
