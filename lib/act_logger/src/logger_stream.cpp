// SPDX-FileCopyrightText: 2025 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_logger/logger_stream.hpp"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/logger.hpp"

namespace act::logger
{

LoggerStream::LoggerStream(const Logger &logger, foundation::LogsLevel::Enum level)
    : m_logger(logger),
      m_level(level),
      m_isOn(logger.wouldBeLogged(level))
{
    if (m_isOn)
    {
        m_text.emplace();
    }
}

LoggerStream::~LoggerStream()
{
    if (m_isOn && m_text && !m_text->view().empty())
    {
        m_logger.write(m_level, m_text->view());
    }
}

} // namespace act::logger
