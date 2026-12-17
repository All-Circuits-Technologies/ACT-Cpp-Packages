// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_logger/text_view.hpp"

#include <concepts>
#include <cstddef>
#include <format>
#include <ios>
#include <iterator>
#include <ostream>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <utility>

namespace act::logger
{

/** @brief What append() accepts: a text, or any type with an `operator<<(std::ostream &)` */
template <typename T>
concept Loggable =
    TextLike<T> || requires(std::ostream &stream, const T &value) { stream << value; };

/** @brief Get a value for std::format: a text as a view, a volatile as a copy, else as it is */
template <typename T>
[[nodiscard]] constexpr decltype(auto) toFormatArg(const T &value)
{
    if constexpr (TextLike<T>)
    {
        return toTextView(value);
    }
    else if constexpr (std::is_volatile_v<T>)
    {
        return static_cast<std::remove_volatile_t<T>>(value);
    }
    else
    {
        return (value);
    }
}

/** @brief A format text, checked against the types of its arguments at compile time */
template <typename... TArgs>
using Format = std::format_string<decltype(toFormatArg(std::declval<const TArgs &>()))...>;

/**
 * @brief A text being written, of any length
 * @note The length is the one of the fixed engine, ignored here.
 */
template <std::size_t>
class BasicText
{
    /* ## Constructors */
  public:
    /** @brief Build an empty text */
    BasicText()
    {
        m_stream << std::boolalpha;
    }

    ~BasicText() = default;
    BasicText(const BasicText &) = delete;
    BasicText(BasicText &&) = delete;
    BasicText &operator=(const BasicText &) = delete;
    BasicText &operator=(BasicText &&) = delete;

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Add a value at the end
     * @note When its `operator<<` throws, what it wrote before stays. A failure it leaves in the
     *       stream does not stop the next values.
     * @param value The value; an 8-bit integer is written as a number
     */
    template <Loggable T>
    void append(const T &value) noexcept
    {
        try
        {
            m_stream.clear();
            if constexpr (std::is_volatile_v<T>)
            {
                // Else a volatile 8-bit integer would not be recognised below
                append(static_cast<std::remove_volatile_t<T>>(value));
            }
            else if constexpr (TextLike<T>)
            {
                m_stream << toTextView(value);
            }
            else if constexpr (std::same_as<T, signed char> || std::same_as<T, unsigned char>)
            {
                m_stream << static_cast<int>(value);
            }
            else
            {
                m_stream << value;
            }
        }
        // NOLINTNEXTLINE(bugprone-empty-catch): a log must not stop the program
        catch (...)
        {
        }
    }

    /**
     * @brief Apply a manipulator that is a template, such as std::endl
     * @param manipulator The manipulator
     */
    void append(std::ostream &(*manipulator)(std::ostream &)) noexcept
    {
        append<std::ostream &(*)(std::ostream &)>(manipulator);
    }

    /**
     * @brief Add a formatted text at the end
     * @note When an argument throws, this text may be lost, what came before stays.
     * @param text The format text
     * @param args Its arguments
     */
    template <typename... TArgs>
    void format(const Format<TArgs...> &text, const TArgs &...args) noexcept
    {
        try
        {
            std::format_to(std::ostreambuf_iterator<char>(m_stream), text, toFormatArg(args)...);
        }
        // NOLINTNEXTLINE(bugprone-empty-catch): a log must not stop the program
        catch (...)
        {
        }
    }

    /**
     * @brief Get what was written
     * @return A view of this object, valid as long as it lives and does not change
     */
    [[nodiscard]] std::string_view view() const noexcept
    {
        return m_stream.view();
    }

    /**
     * @brief Get the stream the text is written to
     * @return The stream, cleared of the failure of a value added before
     */
    [[nodiscard]] std::ostringstream &getStream() noexcept
    {
        m_stream.clear();
        return m_stream;
    }

    /* ## Data members */
  private:
    /** @brief What was written */
    std::ostringstream m_stream;
};

} // namespace act::logger
