// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <string_view>
#include <type_traits>

namespace act::logger
{

/** @brief What the text engines write as a text: a C string, or any type that converts to a view */
template <typename T>
concept TextLike = std::is_convertible_v<const T &, std::string_view>;

/**
 * @brief Get a view of a text
 * @param text The text; a null pointer gives `(null)`
 * @return The view, valid as long as the text
 */
template <TextLike T>
[[nodiscard]] constexpr std::string_view toTextView(const T &text)
{
    if constexpr (std::is_pointer_v<T> || std::is_null_pointer_v<T>)
    {
        if (text == nullptr)
        {
            return "(null)";
        }
    }
    return text;
}

} // namespace act::logger
