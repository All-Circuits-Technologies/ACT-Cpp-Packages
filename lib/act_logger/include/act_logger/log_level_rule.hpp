// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_foundation/text/string.hpp"
#include "act_logger/text.hpp"

#include <string_view>

namespace act::logger
{

/** @brief A level for a path, which no logger needs to have yet */
class LogLevelRule
{
    /* ## Constructors */
  public:
    /**
     * @brief Build a rule, that LogManager::addRule() puts in use
     * @param path The path, copied; it also applies to what follows it after a `/`. Above
     *             PATH_LENGTH, the rule is ignored
     * @param level The level
     */
    constexpr LogLevelRule(std::string_view path, foundation::LogsLevel::Enum level)
        : m_path(path),
          m_level(level)
    {
    }

    LogLevelRule(const LogLevelRule &) = delete;
    LogLevelRule &operator=(const LogLevelRule &) = delete;

    ~LogLevelRule() = default;

    /* ## Data members */
  private:
    friend class LogManager;

    /** @brief The path */
    foundation::String<PATH_LENGTH> m_path;

    /** @brief The level */
    foundation::LogsLevel::Enum m_level;

    /** @brief Next rule of the manager */
    LogLevelRule *m_next = nullptr;
};

} // namespace act::logger
