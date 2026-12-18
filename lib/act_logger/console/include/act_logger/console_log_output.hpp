// SPDX-FileCopyrightText: 2025 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"

#include <string_view>

namespace act::logger
{

/** @brief Writes the lines to stdout, and the most serious ones to stderr instead */
class ConsoleLogOutput final : public AbsLogOutput
{
    /* ## Constructors */
  public:
    /**
     * @brief Build the output, that LogManager::addOutput() puts in use
     * @param layout What its lines look like; must outlive the output
     * @param minLevel The lowest level it writes
     * @param minLevelOnStderr The lowest level written to stderr; NONE to write all to stdout
     */
    explicit ConsoleLogOutput(
        const AbsLogLayout &layout,
        foundation::LogsLevel::Enum minLevel = foundation::LogsLevel::TRACE,
        foundation::LogsLevel::Enum minLevelOnStderr = foundation::LogsLevel::ERR);

    /* ## Methods (members, then non-members) */
  public:
    void write(foundation::LogsLevel::Enum level, std::string_view line) override;

    /* ## Data members */
  private:
    /** @brief The lowest level written to stderr */
    foundation::LogsLevel::Enum m_minLevelOnStderr;
};

} // namespace act::logger
