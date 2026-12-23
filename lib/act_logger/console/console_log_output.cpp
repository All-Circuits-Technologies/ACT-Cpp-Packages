// SPDX-FileCopyrightText: 2025 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_logger/console_log_output.hpp"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"

#include <ios>
#include <iostream>
#include <ostream>
#include <string>
#include <string_view>

namespace act::logger
{

ConsoleLogOutput::ConsoleLogOutput(const AbsLogLayout &layout,
                                   foundation::LogsLevel::Enum minLevel,
                                   foundation::LogsLevel::Enum minLevelOnStderr)
    : AbsLogOutput(layout, minLevel),
      m_minLevelOnStderr(minLevelOnStderr)
{
}

void ConsoleLogOutput::write(foundation::LogsLevel::Enum level, std::string_view line)
{
    std::ostream &stream = level < m_minLevelOnStderr ? std::cout : std::cerr;

    // A failure caused elsewhere in the program would silence the console for good
    stream.clear();
    // One write with its end of line: stderr has no buffer, and another program may write to it
    std::string text(line);
    text += '\n';
    // Not <<, which applies the width left by the program
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    // stdout keeps its lines when it is not a terminal, and a crash would lose them
    stream.flush();
}

} // namespace act::logger
