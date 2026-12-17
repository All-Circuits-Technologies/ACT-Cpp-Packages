// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/abs_logger.hpp"
#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"

#include <string>
#include <string_view>

namespace act::logger
{

/** @brief Gives an AbsLogger as a Logger, for the libraries that only take the second */
class LoggerBridge
{
  public:
    /** @brief Build it for a logger, which must outlive it */
    explicit LoggerBridge(const foundation::AbsLogger &target)
        : m_output(m_layout, target)
    {
        m_manager.addOutput(m_output);
        m_root.setLevel(foundation::LogsLevel::TRACE);
    }

    [[nodiscard]] const Logger &logger() const
    {
        return m_root;
    }

  private:
    struct Layout final : AbsLogLayout
    {
        void write(LineText &line,
                   foundation::LogsLevel::Enum /*level*/,
                   std::string_view /*path*/,
                   std::string_view message) const override
        {
            line.append(message);
        }
    };

    struct Output final : AbsLogOutput
    {
        Output(const Layout &layout, const foundation::AbsLogger &target)
            : AbsLogOutput(layout),
              target(target)
        {
        }

        void write(foundation::LogsLevel::Enum level, std::string_view line) override
        {
            target.log(level, std::string(line));
        }

        const foundation::AbsLogger &target;
    };

    Layout m_layout;
    Output m_output;
    LogManager m_manager;
    Logger m_root{"", m_manager};
};

} // namespace act::logger
