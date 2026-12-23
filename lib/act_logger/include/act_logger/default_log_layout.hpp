// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/text.hpp"

#include <string_view>

namespace act::logger
{

/** @brief Writes `[LEVEL] [path] message`, or `[LEVEL] message` when the path is empty */
class DefaultLogLayout final : public AbsLogLayout
{
    /* ## Methods (members, then non-members) */
  public:
    void write(LineText &line,
               foundation::LogsLevel::Enum level,
               std::string_view path,
               std::string_view message) const override;
};

} // namespace act::logger
