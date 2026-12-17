// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_logger_text/format_reader.hpp"

#include <etl/format.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>

namespace act::logger
{

/**
 * @brief The largest width padded with zeros, as in `{:010}`
 * @note Beyond it, ETL overflows 32 bits and prints another number.
 */
inline constexpr std::size_t MAX_ZERO_PADDED_WIDTH = 10;

/** @brief The largest width: a message cannot show more */
inline constexpr std::size_t MAX_WIDTH = ACT_LOG_MESSAGE_LENGTH;

/** @brief Decimals of a float written with `{:f}` */
inline constexpr unsigned FIXED_DECIMALS = 6;

// Not constexpr: a call stops the build, and the name is the error message
inline void aWidthOrPrecisionTakenFromAnArgumentIsNotSupported()
{
}
inline void anAlignmentCharacterUsedAsTheFillIsNotSupported()
{
}
inline void aWidthPaddedWithZerosAboveTenIsNotSupported()
{
}
inline void aWidthAboveTheLengthOfAMessageIsNotSupported()
{
}
inline void onlyACharCanBeWrittenAsACharacter()
{
}
inline void aFloatTakesNoOtherFormatThanNothingOrFOrDotOneDigitF()
{
}

/**
 * @brief Get the number of decimals a format asks for a float
 * @param spec What follows the colon: empty, `f`, or `.Nf` with one digit
 * @param byDefault The number when the format is empty
 * @return The number, 9 at most
 */
constexpr unsigned decimalsOf(std::string_view spec, unsigned byDefault) noexcept
{
    if (spec.empty())
    {
        return byDefault;
    }
    return spec.front() == '.' ? static_cast<unsigned>(spec[1] - '0') : FIXED_DECIMALS;
}

/** @brief Stop the build on a format that a float does not take */
consteval void checkFloatSpec(std::string_view spec)
{
    constexpr std::string_view WITH_DECIMALS{".Nf"};

    const bool hasDecimals = spec.size() == WITH_DECIMALS.size() && spec[0] == '.' &&
                             spec[1] >= '0' && spec[1] <= '9' && spec[2] == 'f';
    if (!spec.empty() && spec != "f" && !hasDecimals)
    {
        aFloatTakesNoOtherFormatThanNothingOrFOrDotOneDigitF();
    }
}

/**
 * @brief Stop the build on a format that ETL accepts, but writes wrongly or almost without end
 * @param spec What follows the colon
 * @param isChar True when the argument is a char
 */
consteval void checkSpec(std::string_view spec, bool isChar)
{
    constexpr std::string_view ALIGNMENTS{"<>^"};
    constexpr std::string_view SIGNS{"+- "};
    const auto startsWithOneOf = [](std::string_view text, std::string_view characters) {
        return !text.empty() && characters.find(text.front()) != std::string_view::npos;
    };

    // The fill comes before the alignment, and may be a zero
    if (spec.size() > 1 && startsWithOneOf(spec.substr(1), ALIGNMENTS))
    {
        if (startsWithOneOf(spec, ALIGNMENTS))
        {
            anAlignmentCharacterUsedAsTheFillIsNotSupported();
        }
        spec.remove_prefix(2);
    }
    else if (startsWithOneOf(spec, ALIGNMENTS))
    {
        spec.remove_prefix(1);
    }
    if (startsWithOneOf(spec, SIGNS))
    {
        spec.remove_prefix(1);
    }
    if (spec.starts_with('#'))
    {
        spec.remove_prefix(1);
    }
    const bool isPaddedWithZeros = spec.starts_with('0');
    std::size_t width = 0;
    takeNumber(spec, width, MAX_WIDTH);
    if (isPaddedWithZeros && width > MAX_ZERO_PADDED_WIDTH)
    {
        aWidthPaddedWithZerosAboveTenIsNotSupported();
    }
    if (width > MAX_WIDTH)
    {
        aWidthAboveTheLengthOfAMessageIsNotSupported();
    }
    // ETL keeps one byte of a larger integer
    if (!isChar && spec.ends_with('c'))
    {
        onlyACharCanBeWrittenAsACharacter();
    }
}

/**
 * @brief Stop the build on the formats that would hang, or print a wrong value
 * @param text A format text that ETL accepts for these arguments
 */
template <typename... TArgs>
consteval void checkFormat(std::string_view text)
{
    // One more, since an array of zero element has no index
    constexpr std::array<bool, sizeof...(TArgs) + 1> IS_FLOAT{
        std::floating_point<std::remove_cvref_t<TArgs>>...};
    constexpr std::array<bool, sizeof...(TArgs) + 1> IS_CHAR{
        std::same_as<std::remove_cvref_t<TArgs>, char>...};

    FormatReader reader{text};
    while (!reader.isAtEnd())
    {
        const FormatPiece piece = reader.next();
        if (!piece.isField)
        {
            continue;
        }
        // A nested field leaves its opening brace before the first closing one
        if (piece.spec.find('{') != std::string_view::npos)
        {
            aWidthOrPrecisionTakenFromAnArgumentIsNotSupported();
        }
        if (IS_FLOAT.at(piece.argument))
        {
            checkFloatSpec(piece.spec);
        }
        else
        {
            checkSpec(piece.spec, IS_CHAR.at(piece.argument));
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
        checkFormat<TArgs...>(text);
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
