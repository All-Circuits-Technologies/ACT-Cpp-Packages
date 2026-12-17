// SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file recording_logger.hpp
 * @brief Root logger keeping every message of its tree, so a test can check what was logged.
 */

#pragma once

#include "act_foundation/logger/abs_logger.hpp"
#include "act_foundation/logger/logger_stream.hpp"
#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace act::tests
{

/**
 * @brief Root logger at the level TRACE, recording its messages and those of its children instead
 * of printing them
 */
class RecordingLogger : public act::foundation::AbsLogger
{
  public:
    /** @brief One recorded message */
    struct Entry
    {
        act::foundation::LogsLevel::Enum level;
        std::string message;
    };

  public:
    RecordingLogger()
    {
        m_manager.addOutput(m_output);
        m_root.setLevel(act::foundation::LogsLevel::TRACE);
    }

    /** @brief Get the logger to give to the tested code */
    [[nodiscard]] const act::logger::Logger &logger() const
    {
        return m_root;
    }

    operator const act::logger::Logger &() const override
    {
        return m_root;
    }

    void log(act::foundation::LogsLevel::Enum level, const std::string &message) const override
    {
        m_root.log(level, message);
    }

    [[nodiscard]] act::foundation::LoggerStream logStream(
        act::foundation::LogsLevel::Enum level) const override
    {
        return act::foundation::LoggerStream(level, *this);
    }

    void trace(const std::string &message) const override
    {
        log(act::foundation::LogsLevel::TRACE, message);
    }

    [[nodiscard]] act::foundation::LoggerStream traceStream() const override
    {
        return logStream(act::foundation::LogsLevel::TRACE);
    }

    void debug(const std::string &message) const override
    {
        log(act::foundation::LogsLevel::DEBG, message);
    }

    [[nodiscard]] act::foundation::LoggerStream debugStream() const override
    {
        return logStream(act::foundation::LogsLevel::DEBG);
    }

    void info(const std::string &message) const override
    {
        log(act::foundation::LogsLevel::INFO, message);
    }

    [[nodiscard]] act::foundation::LoggerStream infoStream() const override
    {
        return logStream(act::foundation::LogsLevel::INFO);
    }

    void warning(const std::string &message) const override
    {
        log(act::foundation::LogsLevel::WARNING, message);
    }

    [[nodiscard]] act::foundation::LoggerStream warningStream() const override
    {
        return logStream(act::foundation::LogsLevel::WARNING);
    }

    void error(const std::string &message) const override
    {
        log(act::foundation::LogsLevel::ERR, message);
    }

    [[nodiscard]] act::foundation::LoggerStream errorStream() const override
    {
        return logStream(act::foundation::LogsLevel::ERR);
    }

    void fatal(const std::string &message) const override
    {
        log(act::foundation::LogsLevel::FATAL, message);
    }

    [[nodiscard]] act::foundation::LoggerStream fatalStream() const override
    {
        return logStream(act::foundation::LogsLevel::FATAL);
    }

    [[nodiscard]] bool wouldBeLogged(act::foundation::LogsLevel::Enum /*level*/) const override
    {
        return true;
    }

    [[nodiscard]] std::shared_ptr<act::foundation::AbsLogger> createAbsSubLogger(
        const std::string & /*category*/, act::foundation::LogsLevel::Enum /*minLevel*/) override
    {
        return std::make_shared<RecordingLogger>();
    }

    [[nodiscard]] std::shared_ptr<act::foundation::AbsLogger> createAbsSubLogger(
        act::foundation::LogsLevel::Enum /*minLevel*/) override
    {
        return std::make_shared<RecordingLogger>();
    }

  public:
    /** @brief Get every message recorded so far, oldest first */
    [[nodiscard]] const std::vector<Entry> &getEntries() const
    {
        return m_output.entries;
    }

    /** @brief Count the messages recorded with the given level */
    [[nodiscard]] std::size_t count(act::foundation::LogsLevel::Enum level) const
    {
        return static_cast<std::size_t>(
            std::ranges::count_if(m_output.entries,
                                  [level](const Entry &entry) { return entry.level == level; }));
    }

    /** @brief Test if a message with the given level contains the given text */
    [[nodiscard]] bool contains(act::foundation::LogsLevel::Enum level,
                                const std::string &text) const
    {
        return std::ranges::any_of(m_output.entries, [&level, &text](const Entry &entry) {
            return (entry.level == level) && (entry.message.find(text) != std::string::npos);
        });
    }

  private:
    /** @brief The message alone */
    class Layout final : public act::logger::AbsLogLayout
    {
      public:
        void write(act::logger::LineText &line,
                   act::foundation::LogsLevel::Enum /*level*/,
                   std::string_view /*path*/,
                   std::string_view message) const override
        {
            line.append(message);
        }
    };

    class Output final : public act::logger::AbsLogOutput
    {
      public:
        using AbsLogOutput::AbsLogOutput;

        void write(act::foundation::LogsLevel::Enum level, std::string_view line) override
        {
            entries.push_back({level, std::string(line)});
        }

        std::vector<Entry> entries;
    };

    // Mutable: logging is const, and the tests declare this class const
    Layout m_layout;
    mutable Output m_output{m_layout};
    mutable act::logger::LogManager m_manager;
    mutable act::logger::Logger m_root{"", m_manager};
};

} // namespace act::tests
