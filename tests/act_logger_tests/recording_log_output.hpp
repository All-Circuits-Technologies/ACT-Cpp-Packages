// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/abs_log_output.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace act::logger
{

/** @brief Output that keeps the lines it receives, with their level */
class RecordingLogOutput final : public AbsLogOutput
{
  public:
    using AbsLogOutput::AbsLogOutput;

    void write(foundation::LogsLevel::Enum level, std::string_view line) override
    {
        m_levels.push_back(level);
        m_lines.emplace_back(line);
    }

    [[nodiscard]] const std::vector<std::string> &lines() const
    {
        return m_lines;
    }

    [[nodiscard]] const std::vector<foundation::LogsLevel::Enum> &levels() const
    {
        return m_levels;
    }

  private:
    std::vector<std::string> m_lines;
    std::vector<foundation::LogsLevel::Enum> m_levels;
};

} // namespace act::logger
