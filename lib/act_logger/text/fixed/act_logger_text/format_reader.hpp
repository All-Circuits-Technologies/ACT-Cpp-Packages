// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace act::logger
{

/** @brief A part of a format text: a replacement field, or a text to write as it is */
struct FormatPiece
{
    /** @brief The whole part, with the braces of a field */
    std::string_view text;

    /** @brief True for a replacement field, the only one to use the members below */
    bool isField = false;

    /** @brief True when the field names its argument, as `{0}` */
    bool hasIndex = false;

    /** @brief The index of the argument */
    std::size_t argument = 0;

    /** @brief What follows the colon */
    std::string_view spec;
};

/**
 * @brief Remove the digits at the start of a text
 * @param text The text
 * @param[out] value The number they write, or a larger one than `max` when it is above
 * @param max The largest number of interest
 * @return True if there was a digit
 */
constexpr bool takeNumber(std::string_view &text, std::size_t &value, std::size_t max) noexcept
{
    constexpr std::size_t DECIMAL_BASE = 10;

    const std::size_t sizeBefore = text.size();
    value = 0;
    while (!text.empty() && text.front() >= '0' && text.front() <= '9')
    {
        // Stays above max, without overflow
        if (value <= max)
        {
            value = (value * DECIMAL_BASE) + static_cast<std::size_t>(text.front() - '0');
        }
        text.remove_prefix(1);
    }
    return text.size() < sizeBefore;
}

/** @brief Above any index of an argument, which ETL has checked */
inline constexpr std::size_t MAX_ARGUMENT = 1000;

/** @brief Splits a format text that ETL accepts, without nested field */
class FormatReader
{
    /* ## Constructors */
  public:
    /**
     * @brief Start at the beginning of a text
     * @param text The format text
     */
    constexpr explicit FormatReader(std::string_view text) noexcept
        : m_rest(text)
    {
    }

    /* ## Methods (members, then non-members) */
  public:
    /** @brief Tell if the whole text was read */
    [[nodiscard]] constexpr bool isAtEnd() const noexcept
    {
        return m_rest.empty();
    }

    /**
     * @brief Read the next part; not at the end
     * @return The part
     */
    constexpr FormatPiece next() noexcept
    {
        const char first = m_rest.front();
        if (first != '{' && first != '}')
        {
            return {.text = take(std::min(m_rest.find_first_of("{}"), m_rest.size())), .spec = {}};
        }
        if (m_rest.size() > 1 && m_rest[1] == first)
        {
            // A brace written twice
            m_rest.remove_prefix(1);
            return {.text = take(1), .spec = {}};
        }
        return readField(take(m_rest.find('}') + 1));
    }

  private:
    /** @brief Remove the first characters of the rest, and get them */
    constexpr std::string_view take(std::size_t size) noexcept
    {
        std::string_view taken = m_rest;
        taken.remove_suffix(m_rest.size() - size);
        m_rest.remove_prefix(size);
        return taken;
    }

    /** @brief Read a field, from one brace to the other */
    constexpr FormatPiece readField(std::string_view field) noexcept
    {
        FormatPiece piece{.text = field, .isField = true, .spec = field};
        piece.spec.remove_prefix(1);
        piece.spec.remove_suffix(1);
        piece.hasIndex = takeNumber(piece.spec, piece.argument, MAX_ARGUMENT);
        if (!piece.hasIndex)
        {
            piece.argument = m_nextArgument++;
        }
        if (piece.spec.starts_with(':'))
        {
            piece.spec.remove_prefix(1);
        }
        return piece;
    }

    /* ## Data members */
  private:
    /** @brief What is not read yet */
    std::string_view m_rest;

    /** @brief The argument of the next field without index */
    std::size_t m_nextArgument = 0;
};

} // namespace act::logger
