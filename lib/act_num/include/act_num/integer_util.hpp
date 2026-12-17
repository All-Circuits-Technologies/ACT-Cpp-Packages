// SPDX-FileCopyrightText: 2026 Ghislain Mangé <ghislain.mange@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <charconv>
#include <concepts>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

/** @brief Set of helpers for integer values */
namespace act::num::IntegerUtil
{
/* ## Concepts */

/**
 * @brief An integer type which std::in_range accepts: a signed or unsigned integer type, without
 *        const or volatile, so neither bool nor a character type (char, wchar_t, char8_t,
 *        char16_t, char32_t)
 * @note std::in_range makes the program ill-formed with such a type, this concept refuses it
 *       earlier, in the declaration of the functions which use it. uint8_t and int8_t are accepted
 *       (they are unsigned char and signed char), a plain char is not.
 */
template <typename T>
concept CastableInteger =
    std::integral<T> && !std::is_const_v<T> && !std::is_volatile_v<T> && !std::same_as<T, bool> &&
    !std::same_as<T, char> && !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

/**
 * @brief An unsigned integer type which std::from_chars reads as a number: an unsigned integer
 *        type, without const or volatile, so neither bool nor a character type (char8_t, char16_t
 *        and char32_t are unsigned, but they hold a character, not a number)
 * @note uint8_t, uint16_t, uint32_t and uint64_t are accepted.
 */
template <typename T>
concept UnsignedInteger = CastableInteger<T> && std::unsigned_integral<T>;

/* ## Constants */

/** @brief Base of the hexadecimal notation, as std::from_chars takes it */
constexpr int HEXADECIMAL_BASE{16};

/* ## Methods */

/**
 * @brief Convert an integer to another integer type when its value fits, nullopt otherwise
 * @tparam To The type to convert to
 * @tparam From The type of the value, deduced
 * @param value The value to convert
 * @return The value as a @p To when @p To can hold it, std::nullopt otherwise
 * @note A static_cast wraps or truncates a value which does not fit, silently: a 64-bit database
 *       identifier given to a 32-bit field becomes another identifier, and a negative number
 *       becomes a huge unsigned one. This function tells it, so that the caller refuses the value.
 *       The comparison is exact, whatever the signedness of the two types (std::in_range).
 * @note Usable in a constant expression.
 * @note @p To and @p From must be CastableInteger types, neither bool nor a character type.
 */
template <CastableInteger To, CastableInteger From>
constexpr std::optional<To> CheckedCast(From value) noexcept
{
    if (!std::in_range<To>(value))
    {
        return std::nullopt;
    }

    return static_cast<To>(value);
}

/**
 * @brief Read an unsigned integer from a string of hexadecimal digits, nullopt when it is not one
 *        or when the number does not fit
 * @tparam To The unsigned integer type to read
 * @param hex The hexadecimal digits, in lowercase, uppercase or both, and nothing else
 * @return The number as a @p To, std::nullopt when @p hex is empty, holds anything but
 *         hexadecimal digits, or holds a number above the largest value of @p To
 * @note The whole string is the number: a prefix ("0x"), a sign, a space, a separator or a
 *       character after the digits makes it invalid, where strtoul or std::stoul would read what
 *       comes before it and ignore the rest.
 * @note Leading zeros are digits like the others: "00ff" and "ff" are the same number, however
 *       many zeros come first, as long as the number fits @p To.
 * @note Not usable in a constant expression (std::from_chars is not, before C++23).
 * @note @p To must be an UnsignedInteger, neither bool nor a character type.
 */
template <UnsignedInteger To>
std::optional<To> FromHexString(std::string_view hex) noexcept
{
    const char *const first{std::to_address(hex.begin())};
    const char *const last{std::to_address(hex.end())};

    To value{0};
    const std::from_chars_result result{std::from_chars(first, last, value, HEXADECIMAL_BASE)};
    if (result.ec != std::errc{} || result.ptr != last)
    {
        return std::nullopt;
    }

    return value;
}

/**
 * @brief Convert a double to an integer type when it holds a whole number which fits, nullopt
 *        otherwise
 * @tparam To The integer type to convert to
 * @param value The value to convert
 * @return The value as a @p To when it is a whole number between the lowest and the largest value
 *         of @p To, std::nullopt when it has a fractional part, is out of the range of @p To, is
 *         NaN or is an infinity
 * @note A static_cast truncates 2.7 to 2, and is undefined for a value out of the range of the
 *       integer type, NaN and the infinities included. This function tells it, so that the caller
 *       refuses the value. Negative zero is the whole number zero.
 * @note The limits are exact for 64-bit types too: the largest value of a 64-bit type is not a
 *       double and becomes the next power of two when it is converted to one (2^64 for uint64_t),
 *       so a comparison with it would accept that out of range value. The range is checked
 *       against the power of two above the largest value, which a double holds exactly.
 * @note Usable in a constant expression.
 * @note @p To must be a CastableInteger, neither bool nor a character type.
 */
template <CastableInteger To>
constexpr std::optional<To> FromDouble(double value) noexcept
{
    /* The first number above the range of To: 2^digits, which a double holds exactly */
    constexpr double ABOVE_LARGEST{
        2.0 * static_cast<double>(To{1} << (std::numeric_limits<To>::digits - 1))};
    constexpr double LOWEST{static_cast<double>(std::numeric_limits<To>::lowest())};

    /* Written so that NaN, for which every comparison is false, is refused as well */
    const bool isInRange{value >= LOWEST && value < ABOVE_LARGEST};
    if (!isInRange)
    {
        return std::nullopt;
    }

    /* In the range, the conversion is defined: the value is whole when it comes back unchanged */
    const To converted{static_cast<To>(value)};
    if (static_cast<double>(converted) != value)
    {
        return std::nullopt;
    }

    return converted;
}

} // namespace act::num::IntegerUtil
