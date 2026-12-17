// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_logger/logger.hpp"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/text.hpp"

#include <atomic>
#include <string_view>

namespace act::logger
{

Logger::Logger(std::string_view name, LogManager &manager)
    : m_name(name),
      m_parent(nullptr),
      m_manager(manager),
      m_level(foundation::LogsLevel::INFO)
{
    m_manager.add(*this);
}

Logger::Logger(std::string_view name, const Logger &parent)
    : m_name(name),
      m_parent(&parent),
      m_manager(parent.m_manager),
      m_level(LEVEL_OF_PARENT)
{
    m_manager.add(*this);
}

Logger::~Logger()
{
    m_manager.remove(*this);
}

void Logger::setLevel(foundation::LogsLevel::Enum level)
{
    m_level.store(level, std::memory_order_relaxed);
}

bool Logger::wouldBeLogged(foundation::LogsLevel::Enum level) const
{
    const Logger *logger = this;
    int minLevel = logger->m_level.load(std::memory_order_relaxed);
    while (minLevel == LEVEL_OF_PARENT)
    {
        logger = logger->m_parent;
        minLevel = logger->m_level.load(std::memory_order_relaxed);
    }
    return level >= minLevel && level < foundation::LogsLevel::NONE && m_manager.isWritten(level);
}

void Logger::log(foundation::LogsLevel::Enum level, std::string_view message) const
{
    if (!wouldBeLogged(level))
    {
        return;
    }
    // Cuts it, so that a layout has the room to end its line
    MessageText text;
    text.append(message);
    write(level, text);
}

Logger::Path Logger::path() const
{
    Path path;
    // A logger only knows its parent, so each turn climbs from this one to the child of the last
    // name written, and adds its name: for app/motor/phase, app, then motor, then phase
    const Logger *written = nullptr;
    while (written != this)
    {
        const Logger *logger = this;
        while (logger->m_parent != written)
        {
            logger = logger->m_parent;
        }
        if (!path.empty() && !logger->m_name.empty())
        {
            path.append("/");
        }
        path.append(logger->m_name);
        written = logger;
    }
    return path;
}

void Logger::write(foundation::LogsLevel::Enum level, const MessageText &message) const
{
    m_manager.write(level, path(), message.view());
}

} // namespace act::logger
