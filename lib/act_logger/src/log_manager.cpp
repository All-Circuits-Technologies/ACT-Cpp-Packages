// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_logger/log_manager.hpp"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/log_level_rule.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"
// From the folder of the engine chosen by ACT_TEXT
#include "act_logger_text/guard.hpp"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <mutex>
#include <string_view>

namespace act::logger
{
namespace
{

    /** @brief Tell if a path is the one of a rule, or starts with it up to a `/` */
    bool IsUnder(std::string_view path, std::string_view rulePath)
    {
        // Not starts_with(), which calls substr(): an unoptimised build would link its throw
        const auto [inPath, inRule] = std::ranges::mismatch(path, rulePath);
        return inRule == rulePath.end() && (inPath == path.end() || *inPath == '/');
    }

} // namespace

void LogManager::addOutput(AbsLogOutput &output)
{
    const std::lock_guard lock(m_mutex);
    std::atomic<AbsLogOutput *> *link = &m_firstOutput;
    while (AbsLogOutput *other = link->load(std::memory_order_relaxed))
    {
        if (other == &output)
        {
            return;
        }
        link = &other->m_next;
    }
    // It may come from a manager that is gone
    output.m_next.store(nullptr, std::memory_order_relaxed);
    // Release: isWritten(), which takes no mutex, must see the output whole
    link->store(&output, std::memory_order_release);
}

void LogManager::addRule(LogLevelRule &rule)
{
    const std::lock_guard lock(m_mutex);
    for (const LogLevelRule *other = m_firstRule; other != nullptr; other = other->m_next)
    {
        if (other == &rule)
        {
            return;
        }
    }
    rule.m_next = m_firstRule;
    m_firstRule = &rule;

    for (Logger *logger = m_firstLogger; logger != nullptr; logger = logger->m_next)
    {
        if (findRule(*logger) == &rule)
        {
            logger->setLevel(rule.m_level);
        }
    }
}

bool LogManager::setLevel(std::string_view path, foundation::LogsLevel::Enum level)
{
    const std::lock_guard lock(m_mutex);
    bool isFound = false;
    for (Logger *logger = m_firstLogger; logger != nullptr; logger = logger->m_next)
    {
        if (logger->path().view() == path)
        {
            logger->setLevel(level);
            isFound = true;
        }
    }
    return isFound;
}

void LogManager::add(Logger &logger)
{
    const std::lock_guard lock(m_mutex);
    if (const LogLevelRule *rule = findRule(logger))
    {
        logger.setLevel(rule->m_level);
    }
    logger.m_next = m_firstLogger;
    m_firstLogger = &logger;
}

void LogManager::remove(const Logger &logger)
{
    const std::lock_guard lock(m_mutex);
    Logger **link = &m_firstLogger;
    while (*link != &logger)
    {
        // Its children were created after it, so they all come before it
        assert((*link)->m_parent != &logger && "a logger is destroyed before its children");
        link = &(*link)->m_next;
    }
    *link = logger.m_next;
}

bool LogManager::isWritten(foundation::LogsLevel::Enum level) const
{
    for (const AbsLogOutput *output = m_firstOutput.load(std::memory_order_acquire);
         output != nullptr;
         output = output->m_next.load(std::memory_order_acquire))
    {
        if (level >= output->m_minLevel.load(std::memory_order_relaxed))
        {
            return true;
        }
    }
    return false;
}

void LogManager::write(foundation::LogsLevel::Enum level,
                       std::string_view path,
                       std::string_view message)
{
    const std::lock_guard lock(m_mutex);
    for (AbsLogOutput *output = m_firstOutput.load(std::memory_order_relaxed); output != nullptr;
         output = output->m_next.load(std::memory_order_relaxed))
    {
        if (level < output->m_minLevel.load(std::memory_order_relaxed))
        {
            continue;
        }
        callGuarded([&] {
            LineText line;
            output->m_layout.write(line, level, path, message);
            output->write(level, line.view());
        });
    }
}

const LogLevelRule *LogManager::findRule(const Logger &logger) const
{
    const LogLevelRule *found = nullptr;
    const Logger::Path path = logger.path();
    for (const LogLevelRule *rule = m_firstRule; rule != nullptr; rule = rule->m_next)
    {
        if (!rule->m_path.isCut() && IsUnder(path, rule->m_path) &&
            (found == nullptr || rule->m_path.size() > found->m_path.size()))
        {
            found = rule;
        }
    }
    // A rule that is not longer than the path of the parent already applies to the parent
    if (found != nullptr && logger.m_parent != nullptr &&
        found->m_path.size() <= logger.m_parent->path().size())
    {
        return nullptr;
    }
    return found;
}

} // namespace act::logger
