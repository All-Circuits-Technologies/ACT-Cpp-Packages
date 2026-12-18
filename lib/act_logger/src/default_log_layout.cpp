// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_logger/default_log_layout.hpp"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/text.hpp"

#include <string_view>

namespace act::logger
{

void DefaultLogLayout::write(LineText &line,
                             foundation::LogsLevel::Enum level,
                             std::string_view path,
                             std::string_view message) const
{
    line.append('[');
    line.append(foundation::LogsLevel::ToStringView(level));
    line.append("] ");
    if (!path.empty())
    {
        line.append('[');
        line.append(path);
        line.append("] ");
    }
    line.append(message);
}

} // namespace act::logger
