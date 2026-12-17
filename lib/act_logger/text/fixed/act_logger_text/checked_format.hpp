// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <etl/format.h>

#include <cstddef>
#include <string_view>

namespace act::logger
{

/**
 * @brief The largest width padded with zeros, as in `{:010}`
 * @note Beyond it, ETL overflows 32 bits and prints another number.
 */
inline constexpr std::size_t MAX_ZERO_PADDED_WIDTH = 10;

/** @brief Not constexpr: its call stops the build, and its name is the error message */
inline void aWidthOrPrecisionTakenFromAnArgumentIsNotSupported()
{
}

/** @brief Not constexpr: its call stops the build, and its name is the error message */
inline void aWidthPaddedWithZerosAboveTenIsNotSupported()
{
}

/**
 * @brief Tell if a format pads with zeros beyond MAX_ZERO_PADDED_WIDTH
 * @param spec What follows the colon in a replacement field
 * @return True if so
 */
consteval bool isPaddedWithTooManyZeros(std::string_view spec)
{
    constexpr std::string_view ALIGNMENTS{"<>^"};
    constexpr std::string_view SIGNS{"+- "};
    constexpr std::size_t DECIMAL_BASE = 10;

    // The fill character may be a zero, and needs an alignment after it
    if (spec.size() > 1 && ALIGNMENTS.find(spec[1]) != std::string_view::npos)
    {
        spec.remove_prefix(2);
    }
    else if (!spec.empty() && ALIGNMENTS.find(spec.front()) != std::string_view::npos)
    {
        spec.remove_prefix(1);
    }
    if (!spec.empty() && SIGNS.find(spec.front()) != std::string_view::npos)
    {
        spec.remove_prefix(1);
    }
    if (spec.starts_with('#'))
    {
        spec.remove_prefix(1);
    }
    if (!spec.starts_with('0'))
    {
        return false;
    }
    std::size_t width = 0;
    while (!spec.empty() && spec.front() >= '0' && spec.front() <= '9')
    {
        width = (width * DECIMAL_BASE) + static_cast<std::size_t>(spec.front() - '0');
        spec.remove_prefix(1);
    }
    return width > MAX_ZERO_PADDED_WIDTH;
}

/**
 * @brief Stop the build on the formats that ETL accepts, but writes without end or wrongly
 * @param text A format text that ETL accepts
 */
consteval void checkFormat(std::string_view text)
{
    while (!text.empty())
    {
        const bool isBrace = text.front() == '{';
        text.remove_prefix(1);
        if (!isBrace)
        {
            continue;
        }
        if (text.starts_with('{'))
        {
            text.remove_prefix(1);
            continue;
        }
        // A nested field leaves its opening brace before the first closing one
        const std::string_view field = text.substr(0, text.find('}'));
        text.remove_prefix(field.size());
        if (field.find('{') != std::string_view::npos)
        {
            aWidthOrPrecisionTakenFromAnArgumentIsNotSupported();
        }
        const std::size_t colon = field.find(':');
        if (colon != std::string_view::npos && isPaddedWithTooManyZeros(field.substr(colon + 1)))
        {
            aWidthPaddedWithZerosAboveTenIsNotSupported();
        }
    }
}

/** @brief A format text of ETL, without those that checkFormat() refuses */
template <typename... TArgs>
class CheckedFormat
{
    /* ## Constructors */
  public:
    /**
     * @brief Check a format text, at compile time
     * @param text The format text
     */
    // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions)
    consteval CheckedFormat(const char *text)
        : m_text(text)
    {
        checkFormat(text);
    }

    /* ## Methods (members, then non-members) */
  public:
    /** @brief Get the format text, as ETL takes it */
    [[nodiscard]] constexpr const etl::format_string<TArgs...> &get() const noexcept
    {
        return m_text;
    }

    /* ## Data members */
  private:
    /** @brief The format text, checked by ETL */
    etl::format_string<TArgs...> m_text;
};

} // namespace act::logger
