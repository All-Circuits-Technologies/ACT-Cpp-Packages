// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/text.hpp"

#include <string_view>

namespace act::logger
{

/**
 * @brief What a line looks like
 *
 * Several outputs can share one.
 *
 * @warning It must not log, nor call code that logs: the thread would block.
 */
class AbsLogLayout
{
    /* ## Constructors */
  protected:
    // Not virtual: a virtual one would link operator delete
    ~AbsLogLayout() = default;

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Write a line, without end of line
     * @param line Where to write it, empty
     * @param level The level of the message
     * @param path The names from the root joined by `/`; empty for a root without name
     * @param message The message
     */
    virtual void write(LineText &line,
                       foundation::LogsLevel::Enum level,
                       std::string_view path,
                       std::string_view message) const = 0;
};

} // namespace act::logger
