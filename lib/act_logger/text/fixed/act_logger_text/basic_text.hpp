// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_logger/text_view.hpp"
#include "act_logger_text/checked_format.hpp"
#include "act_logger_text/format_with_floats.hpp"
#include "act_logger_text/text_writer.hpp"

#include <etl/format.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <type_traits>
#include <utility>

namespace act::logger
{

/** @brief The integers written as a number: neither bool, nor a character, nor beyond 64 bits */
template <typename T>
concept LoggableInteger =
    std::integral<T> && sizeof(T) <= sizeof(std::int64_t) && !std::same_as<T, bool> &&
    !std::same_as<T, char> && !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

/** @brief What append() and format() accept */
template <typename T>
concept Loggable = TextLike<T> || LoggableInteger<T> || std::floating_point<T> ||
                   std::same_as<T, bool> || std::same_as<T, char>;

/** @brief Get a value as ETL formats it: a text as a view, a volatile as a copy, else as it is */
template <typename T>
[[nodiscard]] constexpr decltype(auto) toFormatArg(const T &value)
{
    if constexpr (TextLike<T>)
    {
        const std::string_view text = toTextView(value);
        return etl::string_view{text.data(), text.size()};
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

/**
 * @brief A format text, checked against the types of its arguments at compile time
 * @note The README of act_logger lists the formats that are refused, and those whose result differs
 *       from std::format.
 */
template <typename... TArgs>
using Format = CheckedFormat<decltype(toFormatArg(std::declval<const TArgs &>()))...>;

/**
 * @brief A text being written, of N characters at most, stored in the object
 *
 * A text that does not fit is cut, and ends with CUT_MARK.
 */
template <std::size_t N>
class BasicText
{
    static_assert(N >= CUT_MARK.size());

    /* ## Constructors */
  public:
    /** @brief Build an empty text */
    BasicText() noexcept = default;

    ~BasicText() = default;
    BasicText(const BasicText &) = delete;
    BasicText(BasicText &&) = delete;
    BasicText &operator=(const BasicText &) = delete;
    BasicText &operator=(BasicText &&) = delete;

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Add a value at the end
     * @param value The value; an 8-bit integer is written as a number
     */
    template <Loggable T>
    void append(const T &value) noexcept
    {
        if constexpr (std::is_volatile_v<T>)
        {
            // Else a volatile bool or char would be written as a number
            append(static_cast<std::remove_volatile_t<T>>(value));
        }
        else if constexpr (TextLike<T>)
        {
            m_writer.appendText(toTextView(value));
        }
        else if constexpr (std::same_as<T, bool>)
        {
            m_writer.appendText(value ? "true" : "false");
        }
        else if constexpr (std::same_as<T, char>)
        {
            m_writer.push_back(value);
        }
        else if constexpr (std::floating_point<T>)
        {
            m_writer.appendFloat(static_cast<double>(value));
        }
        else if constexpr (std::signed_integral<T>)
        {
            m_writer.appendSigned(value);
        }
        else
        {
            m_writer.appendUnsigned(value);
        }
    }

    /**
     * @brief Add a formatted text at the end
     * @param text The format text
     * @param args Its arguments
     */
    template <Loggable... TArgs>
    void format(const Format<TArgs...> &text, const TArgs &...args) noexcept
    {
        if constexpr ((std::floating_point<TArgs> || ...))
        {
            const etl::string_view characters = text.get().get();
            formatWithFloats(m_writer,
                             {characters.data(), characters.size()},
                             toFormatArg(args)...);
        }
        else
        {
            etl::format_to(std::back_inserter(m_writer), text.get(), toFormatArg(args)...);
        }
    }

    /**
     * @brief Get what was written
     * @return A view of this object, valid as long as it lives and does not change
     */
    [[nodiscard]] std::string_view view() const noexcept
    {
        return m_writer.view();
    }

    /* ## Data members */
  private:
    /** @brief The characters; before the writer, which refers to them */
    std::array<char, N> m_buffer{};

    /** @brief Writes in m_buffer */
    TextWriter m_writer{m_buffer};
};

} // namespace act::logger
