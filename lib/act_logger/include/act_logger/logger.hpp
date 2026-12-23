// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_foundation/text/string.hpp"
#include "act_logger/logger_stream.hpp"
#include "act_logger/text.hpp"
#include "act_logger/text_view.hpp"

#include <atomic>
#include <string_view>
#include <type_traits>

namespace act::logger
{

class LogManager;

/** @brief Below it nothing is logged, and calls such as debug() are left out of the binary */
inline constexpr foundation::LogsLevel::Enum MIN_LEVEL = foundation::LogsLevel::ACT_LOG_MIN_LEVEL;

/** @brief What the stream of a level is: one that logs, unless the level is below MIN_LEVEL */
template <foundation::LogsLevel::Enum LEVEL>
using StreamOfLevel = std::conditional_t<(LEVEL >= MIN_LEVEL), LoggerStream, NullLoggerStream>;

/**
 * @brief Writes the lines of a part of the program, under its name and those of its parents
 *
 * It is created, destroyed, set and used from any thread.
 */
class Logger
{
    /* ## Constructors */
  public:
    /**
     * @brief Build a root, at the level INFO
     * @param name Its name, copied and cut to NAME_LENGTH; left out of the paths if empty
     * @param manager Where its lines go; must outlive the logger
     */
    Logger(std::string_view name, LogManager &manager);

    /**
     * @brief Build a child, at the level of its parent
     * @param name Its name, copied and cut to NAME_LENGTH; may hold `/`; left out of the paths if
     *             empty
     * @param parent Its parent; must outlive the logger
     */
    Logger(std::string_view name, const Logger &parent);

    /** @brief A temporary parent would be gone before its child */
    Logger(std::string_view name, const Logger &&parent) = delete;

    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;

    ~Logger();

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Set its level, and the one of its children that have none of their own
     * @param level The lowest level it writes; NONE to write nothing
     */
    void setLevel(foundation::LogsLevel::Enum level);

    /**
     * @brief Tell if a line would be written
     * @param level The level of the line
     * @return False below MIN_LEVEL, for NONE, and when no output writes this level
     */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE bool wouldBeLogged(foundation::LogsLevel::Enum level) const
    {
        return IsKept(level) && isOn(level);
    }

    /* ## With a level known at run time: below MIN_LEVEL, their code stays in the binary */
  public:
    /**
     * @brief Write a line
     * @param level Its level; nothing is written for NONE
     * @param message The message, of any text type, as it is: braces are ordinary characters
     */
    // The default type is for a message in braces, as {data, size}
    template <TextLike T = std::string_view>
    void log(foundation::LogsLevel::Enum level, const T &message) const
    {
        logText(level, toTextView(message));
    }

    /**
     * @brief Write a line from a format, as `log(level, "v {}", value)`
     * @param level Its level; nothing is written for NONE
     * @param format The format, checked at compile time
     * @param first The first argument: a text without argument is not a format
     * @param rest The other arguments
     */
    template <typename TFirst, typename... TRest>
    void log(foundation::LogsLevel::Enum level,
             const Format<TFirst, TRest...> &format,
             const TFirst &first,
             const TRest &...rest) const
    {
        if (!wouldBeLogged(level))
        {
            return;
        }
        MessageText message;
        message.format(format, first, rest...);
        write(level, message.view());
    }

    /**
     * @brief Write a line with `<<`
     * @param level Its level; nothing is written for NONE
     * @return The stream, which writes the line when it is destroyed
     */
    [[nodiscard]] LoggerStream logStream(foundation::LogsLevel::Enum level) const
    {
        return {*this, level};
    }

    /* ## One set per level: a text, a format, a stream */
  public:
    /** @brief Write a line at the level TRACE */
    template <TextLike T = std::string_view>
    ACT_LOG_ALWAYS_INLINE void trace(const T &message) const
    {
        if (IsKept(foundation::LogsLevel::TRACE))
        {
            logText(foundation::LogsLevel::TRACE, toTextView(message));
        }
    }

    /** @brief Write a line at the level TRACE from a format, see log() */
    template <typename TFirst, typename... TRest>
    ACT_LOG_ALWAYS_INLINE void trace(const Format<TFirst, TRest...> &format,
                                     const TFirst &first,
                                     const TRest &...rest) const
    {
        if (IsKept(foundation::LogsLevel::TRACE))
        {
            log(foundation::LogsLevel::TRACE, format, first, rest...);
        }
    }

    /** @brief Write a line at the level TRACE with `<<`, see logStream() */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE StreamOfLevel<foundation::LogsLevel::TRACE> traceStream()
        const
    {
        return {*this, foundation::LogsLevel::TRACE};
    }

    /** @brief Write a line at the level DEBG */
    template <TextLike T = std::string_view>
    ACT_LOG_ALWAYS_INLINE void debug(const T &message) const
    {
        if (IsKept(foundation::LogsLevel::DEBG))
        {
            logText(foundation::LogsLevel::DEBG, toTextView(message));
        }
    }

    /** @brief Write a line at the level DEBG from a format, see log() */
    template <typename TFirst, typename... TRest>
    ACT_LOG_ALWAYS_INLINE void debug(const Format<TFirst, TRest...> &format,
                                     const TFirst &first,
                                     const TRest &...rest) const
    {
        if (IsKept(foundation::LogsLevel::DEBG))
        {
            log(foundation::LogsLevel::DEBG, format, first, rest...);
        }
    }

    /** @brief Write a line at the level DEBG with `<<`, see logStream() */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE StreamOfLevel<foundation::LogsLevel::DEBG> debugStream()
        const
    {
        return {*this, foundation::LogsLevel::DEBG};
    }

    /** @brief Write a line at the level INFO */
    template <TextLike T = std::string_view>
    ACT_LOG_ALWAYS_INLINE void info(const T &message) const
    {
        if (IsKept(foundation::LogsLevel::INFO))
        {
            logText(foundation::LogsLevel::INFO, toTextView(message));
        }
    }

    /** @brief Write a line at the level INFO from a format, see log() */
    template <typename TFirst, typename... TRest>
    ACT_LOG_ALWAYS_INLINE void info(const Format<TFirst, TRest...> &format,
                                    const TFirst &first,
                                    const TRest &...rest) const
    {
        if (IsKept(foundation::LogsLevel::INFO))
        {
            log(foundation::LogsLevel::INFO, format, first, rest...);
        }
    }

    /** @brief Write a line at the level INFO with `<<`, see logStream() */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE StreamOfLevel<foundation::LogsLevel::INFO> infoStream()
        const
    {
        return {*this, foundation::LogsLevel::INFO};
    }

    /** @brief Write a line at the level WARNING */
    template <TextLike T = std::string_view>
    ACT_LOG_ALWAYS_INLINE void warning(const T &message) const
    {
        if (IsKept(foundation::LogsLevel::WARNING))
        {
            logText(foundation::LogsLevel::WARNING, toTextView(message));
        }
    }

    /** @brief Write a line at the level WARNING from a format, see log() */
    template <typename TFirst, typename... TRest>
    ACT_LOG_ALWAYS_INLINE void warning(const Format<TFirst, TRest...> &format,
                                       const TFirst &first,
                                       const TRest &...rest) const
    {
        if (IsKept(foundation::LogsLevel::WARNING))
        {
            log(foundation::LogsLevel::WARNING, format, first, rest...);
        }
    }

    /** @brief Write a line at the level WARNING with `<<`, see logStream() */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE StreamOfLevel<foundation::LogsLevel::WARNING>
    warningStream() const
    {
        return {*this, foundation::LogsLevel::WARNING};
    }

    /** @brief Write a line at the level ERR */
    template <TextLike T = std::string_view>
    ACT_LOG_ALWAYS_INLINE void error(const T &message) const
    {
        if (IsKept(foundation::LogsLevel::ERR))
        {
            logText(foundation::LogsLevel::ERR, toTextView(message));
        }
    }

    /** @brief Write a line at the level ERR from a format, see log() */
    template <typename TFirst, typename... TRest>
    ACT_LOG_ALWAYS_INLINE void error(const Format<TFirst, TRest...> &format,
                                     const TFirst &first,
                                     const TRest &...rest) const
    {
        if (IsKept(foundation::LogsLevel::ERR))
        {
            log(foundation::LogsLevel::ERR, format, first, rest...);
        }
    }

    /** @brief Write a line at the level ERR with `<<`, see logStream() */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE StreamOfLevel<foundation::LogsLevel::ERR> errorStream()
        const
    {
        return {*this, foundation::LogsLevel::ERR};
    }

    /** @brief Write a line at the level FATAL; the program goes on */
    template <TextLike T = std::string_view>
    ACT_LOG_ALWAYS_INLINE void fatal(const T &message) const
    {
        if (IsKept(foundation::LogsLevel::FATAL))
        {
            logText(foundation::LogsLevel::FATAL, toTextView(message));
        }
    }

    /** @brief Write a line at the level FATAL from a format, see log(); the program goes on */
    template <typename TFirst, typename... TRest>
    ACT_LOG_ALWAYS_INLINE void fatal(const Format<TFirst, TRest...> &format,
                                     const TFirst &first,
                                     const TRest &...rest) const
    {
        if (IsKept(foundation::LogsLevel::FATAL))
        {
            log(foundation::LogsLevel::FATAL, format, first, rest...);
        }
    }

    /** @brief Write a line at the level FATAL with `<<`, see logStream(); the program goes on */
    [[nodiscard]] ACT_LOG_ALWAYS_INLINE StreamOfLevel<foundation::LogsLevel::FATAL> fatalStream()
        const
    {
        return {*this, foundation::LogsLevel::FATAL};
    }

  private:
    friend class CLineWriter;
    friend class LogManager;
    friend class LoggerStream;

    /** @brief The path of a logger */
    using Path = foundation::String<PATH_LENGTH>;

    /**
     * @brief Tell if the calls of a level are in the binary
     *
     * An ordinary `if` on it still compiles what it leaves out, so that a mistake there is found.
     */
    [[nodiscard]] static constexpr bool IsKept(foundation::LogsLevel::Enum level)
    {
        return level >= MIN_LEVEL;
    }

    /** @brief Do what wouldBeLogged() says, without MIN_LEVEL */
    [[nodiscard]] bool isOn(foundation::LogsLevel::Enum level) const;

    /** @brief Write a line from a text, if its level is on */
    void logText(foundation::LogsLevel::Enum level, std::string_view message) const;

    /** @brief Build the path: the names from the root, joined by `/` */
    [[nodiscard]] Path path() const;

    /** @brief Write a message whose level was checked, of MESSAGE_LENGTH at most with fixed */
    void write(foundation::LogsLevel::Enum level, std::string_view message) const;

    /* ## Data members */
  private:
    /** @brief The value of m_level that follows the parent */
    static constexpr int LEVEL_OF_PARENT = -1;

    /** @brief Its name */
    foundation::String<NAME_LENGTH> m_name;

    /** @brief Its parent, null for a root */
    const Logger *m_parent;

    /** @brief Where its lines go */
    LogManager &m_manager;

    /** @brief A LogsLevel::Enum, or LEVEL_OF_PARENT, which a root never has */
    std::atomic<int> m_level;

    /** @brief Next logger of the manager, protected by its mutex */
    Logger *m_next = nullptr;
};

} // namespace act::logger
