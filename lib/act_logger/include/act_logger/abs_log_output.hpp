// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"

#include <atomic>
#include <string_view>

namespace act::logger
{

/** @brief Where the lines go, with their layout and a minimum level */
class AbsLogOutput
{
    /* ## Constructors */
  public:
    /**
     * @brief Build an output, that LogManager::addOutput() puts in use
     * @param layout What its lines look like; must outlive the output
     * @param minLevel The lowest level it writes
     */
    constexpr explicit AbsLogOutput(
        const AbsLogLayout &layout,
        foundation::LogsLevel::Enum minLevel = foundation::LogsLevel::TRACE)
        : m_layout(layout),
          m_minLevel(minLevel)
    {
    }

    AbsLogOutput(const AbsLogOutput &) = delete;
    AbsLogOutput &operator=(const AbsLogOutput &) = delete;

  protected:
    // Not virtual: a virtual one would link operator delete
    ~AbsLogOutput() = default;

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Set the lowest level the output writes, from any thread
     * @param minLevel The level; NONE to write nothing
     */
    void setMinLevel(foundation::LogsLevel::Enum minLevel)
    {
        m_minLevel.store(minLevel, std::memory_order_relaxed);
    }

    /**
     * @brief Write a line; never called by two threads at once
     * @warning It must not log, nor call code that logs: the thread would block.
     * @param level The level of the line
     * @param line The line, without end of line; only valid during the call
     */
    virtual void write(foundation::LogsLevel::Enum level, std::string_view line) = 0;

    /* ## Data members */
  private:
    friend class LogManager;

    /** @brief What the lines look like */
    const AbsLogLayout &m_layout;

    /** @brief Lowest level written */
    std::atomic<foundation::LogsLevel::Enum> m_minLevel;

    /** @brief Next output of the manager */
    std::atomic<AbsLogOutput *> m_next{nullptr};
};

} // namespace act::logger
