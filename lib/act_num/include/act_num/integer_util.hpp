// SPDX-FileCopyrightText: 2026 Ghislain Mangé <ghislain.mange@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <concepts>
#include <optional>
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

} // namespace act::num::IntegerUtil
