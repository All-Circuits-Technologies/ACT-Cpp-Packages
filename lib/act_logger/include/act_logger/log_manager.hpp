// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/log_level_rule.hpp"
#include "act_os/mutex.hpp"

#include <atomic>
#include <string_view>

namespace act::logger
{

class Logger;

/**
 * @brief What the loggers of a program share: the outputs, and the levels set by path
 *
 * It is used from any thread, can be a global, and must outlive its loggers.
 */
class LogManager
{
    /* ## Constructors */
  public:
    /** @brief Build a manager without output: nothing is written until one is added */
    constexpr LogManager() = default;

    LogManager(const LogManager &) = delete;
    LogManager &operator=(const LogManager &) = delete;

    ~LogManager() = default;

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Add an output, which receives the lines from now on
     * @param output The output; must outlive the manager, and have no other one. Adding it again
     *               does nothing
     */
    void addOutput(AbsLogOutput &output);

    /**
     * @brief Set a level for a path, for the loggers that exist and for the next ones
     *
     * The rule with the longest path applies, and the last added of two with the same path. It
     * replaces the level a logger had, except when the rule already applies to its parent.
     *
     * @param rule The rule; must outlive the manager, and have no other one. Adding it again does
     *             nothing
     */
    void addRule(LogLevelRule &rule);

    /**
     * @brief Set the level of the loggers that have a path, as Logger::setLevel() does
     * @param path The whole path, such as `app/motor`; above PATH_LENGTH, no logger has it
     * @param level The level
     * @return False when no logger has this path
     */
    bool setLevel(std::string_view path, foundation::LogsLevel::Enum level);

    /* ## Use by Logger */
  private:
    friend class Logger;

    /** @brief Add a logger, and apply the rules to it */
    void add(Logger &logger);

    /** @brief Remove a logger: no other thread reaches it any more */
    void remove(const Logger &logger);

    /** @brief Tell if at least one output writes a level; takes no mutex */
    [[nodiscard]] bool isWritten(foundation::LogsLevel::Enum level) const;

    /** @brief Write a line to the outputs */
    void write(foundation::LogsLevel::Enum level, std::string_view path, std::string_view message);

    /** @brief Find the rule of a logger, or null; with the mutex taken */
    [[nodiscard]] const LogLevelRule *findRule(const Logger &logger) const;

    /* ## Data members */
  private:
    /** @brief Protects the lists, and the writing of a line */
    os::Mutex m_mutex;

    /** @brief First output. Outputs are only ever added, so the list is read without the mutex */
    std::atomic<AbsLogOutput *> m_firstOutput{nullptr};

    /** @brief Last rule added */
    LogLevelRule *m_firstRule = nullptr;

    /** @brief Last logger created, so a logger comes before its parent */
    Logger *m_firstLogger = nullptr;
};

} // namespace act::logger
