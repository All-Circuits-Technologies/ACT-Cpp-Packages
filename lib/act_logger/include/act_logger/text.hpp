// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

// From the folder of the engine chosen by ACT_TEXT
#include "act_logger_text/basic_text.hpp" // IWYU pragma: export

#include <concepts>
#include <cstddef>
#include <string_view>

namespace act::logger
{

/** @brief Characters of a message with the fixed engine, and of a message from C with both */
inline constexpr std::size_t MESSAGE_LENGTH = ACT_LOG_MESSAGE_LENGTH;

/** @brief Characters of the name of a logger */
inline constexpr std::size_t NAME_LENGTH = 32;

/** @brief Characters of the path of a logger */
inline constexpr std::size_t PATH_LENGTH = 96;

/** @brief Characters a layout can add to the path and the message, with the fixed engine */
inline constexpr std::size_t LAYOUT_LENGTH = 48;

/** @brief The text of a message */
using MessageText = BasicText<MESSAGE_LENGTH>;

/** @brief The text of a whole line */
using LineText = BasicText<MESSAGE_LENGTH + PATH_LENGTH + LAYOUT_LENGTH>;

/** @brief What each engine gives */
template <typename T>
concept TextEngine =
    std::default_initializable<T> && !std::copy_constructible<T> && !std::move_constructible<T> &&
    requires(
        T text, const T &written, std::string_view view, Format<int, std::string_view> format) {
        { text.append(view) } noexcept -> std::same_as<void>;
        { text.append("text") } noexcept -> std::same_as<void>;
        { text.append('c') } noexcept -> std::same_as<void>;
        { text.append(true) } noexcept -> std::same_as<void>;
        { text.append(1) } noexcept -> std::same_as<void>;
        { text.append(1.0) } noexcept -> std::same_as<void>;
        { text.format(format, 1, view) } noexcept -> std::same_as<void>;
        { written.view() } noexcept -> std::same_as<std::string_view>;
    };

static_assert(TextEngine<MessageText> && TextEngine<LineText>);

} // namespace act::logger
