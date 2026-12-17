// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_foundation/text/string.hpp"
#include "act_logger/text.hpp"

#include <atomic>
#include <string_view>

namespace act::logger
{

class LogManager;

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
     * @param name Its name, copied and cut to NAME_LENGTH; may hold `/`
     * @param parent Its parent; must outlive the logger
     */
    Logger(std::string_view name, const Logger &parent);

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
     * @brief Tell if a line would be written, by at least one output
     * @param level The level of the line
     * @return False for NONE
     */
    [[nodiscard]] bool wouldBeLogged(foundation::LogsLevel::Enum level) const;

    /**
     * @brief Write a line
     * @param level Its level; nothing is written for NONE
     * @param message The message, as it is: braces are ordinary characters
     */
    void log(foundation::LogsLevel::Enum level, std::string_view message) const;

    /** @brief Write a line at the level TRACE */
    void trace(std::string_view message) const
    {
        log(foundation::LogsLevel::TRACE, message);
    }

    /** @brief Write a line at the level DEBG */
    void debug(std::string_view message) const
    {
        log(foundation::LogsLevel::DEBG, message);
    }

    /** @brief Write a line at the level INFO */
    void info(std::string_view message) const
    {
        log(foundation::LogsLevel::INFO, message);
    }

    /** @brief Write a line at the level WARNING */
    void warning(std::string_view message) const
    {
        log(foundation::LogsLevel::WARNING, message);
    }

    /** @brief Write a line at the level ERR */
    void error(std::string_view message) const
    {
        log(foundation::LogsLevel::ERR, message);
    }

    /** @brief Write a line at the level FATAL; the program goes on */
    void fatal(std::string_view message) const
    {
        log(foundation::LogsLevel::FATAL, message);
    }

  private:
    friend class LogManager;

    /** @brief The path of a logger */
    using Path = foundation::String<PATH_LENGTH>;

    /** @brief Build the path: the names from the root, joined by `/` */
    [[nodiscard]] Path path() const;

    /** @brief Write a message whose level was checked */
    void write(foundation::LogsLevel::Enum level, const MessageText &message) const;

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
