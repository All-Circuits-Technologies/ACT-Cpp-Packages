// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_logger_text/checked_format.hpp"
#include "act_logger_text/format_reader.hpp"
#include "act_logger_text/text_writer.hpp"

#include <etl/format.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <string_view>
#include <type_traits>

namespace act::logger
{

/** @brief What ETL receives in place of a float, and never reads */
inline constexpr bool FLOAT_PLACEHOLDER = false;

/** @brief Get a value as a float, or zero when it is not one */
template <typename T>
[[nodiscard]] constexpr double toFloat([[maybe_unused]] const T &value) noexcept
{
    if constexpr (std::floating_point<T>)
    {
        return static_cast<double>(value);
    }
    else
    {
        return 0.0;
    }
}

/** @brief Get a value as it is, or the placeholder of a float */
template <typename T>
[[nodiscard]] constexpr const auto &withoutFloat([[maybe_unused]] const T &value) noexcept
{
    if constexpr (std::floating_point<T>)
    {
        return FLOAT_PLACEHOLDER;
    }
    else
    {
        return value;
    }
}

/**
 * @brief Format a text that has floats: they are written by the writer, the other values by ETL
 * @note The floats of ETL overflow above 1.8e19, ignore the precision, and take much more flash.
 * @param writer Where the text goes
 * @param text A format text that CheckedFormat accepts for these arguments
 * @param args Its arguments, as ETL takes them
 */
template <typename... TArgs>
void formatWithFloats(TextWriter &writer, std::string_view text, const TArgs &...args) noexcept
{
    using Output = std::back_insert_iterator<TextWriter>;

    // Private to ETL, but without it ETL links its code for floats
    constexpr auto WITHOUT_FLOATS = etl::private_format::args_mask<
        std::conditional_t<std::floating_point<TArgs>, etl::monostate, TArgs>...>::value;
    constexpr std::array<bool, sizeof...(TArgs)> IS_FLOAT{std::floating_point<TArgs>...};

    const std::array<double, sizeof...(TArgs)> floats{toFloat(args)...};
    auto store = etl::make_format_args<Output>(withoutFloat(args)...);
    const auto values = store.get();

    FormatReader reader{text};
    while (!reader.isAtEnd())
    {
        const FormatPiece piece = reader.next();
        if (!piece.isField)
        {
            writer.appendText(piece.text);
        }
        else if (IS_FLOAT[piece.argument])
        {
            writer.appendFloat(floats[piece.argument],
                               decimalsOf(piece.spec, TextWriter::DEFAULT_DECIMALS));
        }
        else
        {
            // ETL sees this field alone: without index, it takes the first argument
            const std::size_t first = piece.hasIndex ? 0 : piece.argument;
            etl::vformat_to<Output, WITHOUT_FLOATS>(
                std::back_inserter(writer),
                etl::string_view{piece.text.data(), piece.text.size()},
                etl::format_args<Output>{values.subspan(first)});
        }
    }
}

} // namespace act::logger
