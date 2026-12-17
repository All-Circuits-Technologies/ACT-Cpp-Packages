// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Théo Magne
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_logger_text/text_writer.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace act::logger
{

namespace
{

    /** @brief Room for the digits of the longest integer */
    constexpr std::size_t DIGITS_SIZE = std::numeric_limits<std::uint64_t>::digits10 + 1;

    /** @brief The zeros that pad the decimals of a float: as many as the most decimals */
    constexpr std::string_view ZEROS{"000000000"};

    /** @brief The base of the numbers written */
    constexpr std::uint64_t DECIMAL_BASE = 10;

    /** @brief From this magnitude, a float is written as a limit */
    constexpr double FLOAT_LIMIT = 1e15;

    /** @brief A float without its sign, as two integers */
    struct Decimal
    {
        std::uint64_t units;
        std::uint64_t decimals;
    };

    /**
     * @brief Round a float to a number of decimals: to the nearest, and a tie to the even digit
     * @param value The float, from 0 to FLOAT_LIMIT
     * @param scale 10 to the power of the number of decimals, 10^9 at most
     * @return The units, and the decimals as a count of 1/scale
     */
    Decimal roundTo(double value, std::uint64_t scale)
    {
        constexpr double HALF = 0.5;

        Decimal result{.units = static_cast<std::uint64_t>(value), .decimals = 0};
        const double fraction = value - static_cast<double>(result.units);
        const auto factor = static_cast<double>(scale);

        // fraction * factor exactly, as scaled + error: 10^9 has 21 significant bits, so each half
        // of the fraction times the factor fits in a double. The product alone would be rounded,
        // and 0.15 would become a tie.
        const auto high = static_cast<double>(static_cast<float>(fraction));
        const double highPart = high * factor;
        const double lowPart = (fraction - high) * factor;
        const double scaled = highPart + lowPart;
        const double error = lowPart - (scaled - highPart);

        result.decimals = static_cast<std::uint64_t>(scaled);
        const double rest = scaled - static_cast<double>(result.decimals);
        const bool isOdd = (((result.units * scale) + result.decimals) % 2) != 0;
        if (rest > HALF || (rest == HALF && (error > 0 || (error == 0 && isOdd))))
        {
            ++result.decimals;
        }
        if (result.decimals == scale)
        {
            ++result.units;
            result.decimals = 0;
        }
        return result;
    }

    /**
     * @brief Write an integer in decimal
     * @param value The integer
     * @param buffer The buffer written to
     * @return What was written, in the buffer
     */
    std::string_view toDigits(std::uint64_t value, std::array<char, DIGITS_SIZE> &buffer)
    {
        const std::to_chars_result result =
            std::to_chars(std::to_address(buffer.begin()), std::to_address(buffer.end()), value);
        return {buffer.data(), static_cast<std::size_t>(std::distance(buffer.data(), result.ptr))};
    }

} // namespace

TextWriter::TextWriter(std::span<char> buffer) noexcept
    : m_buffer(buffer)
{
}

void TextWriter::appendText(std::string_view text) noexcept
{
    if (m_isCut)
    {
        return;
    }
    // Not substr(), which may throw: an unoptimised build would link it
    const std::size_t kept = std::min(text.size(), m_buffer.size() - m_size);
    std::ranges::copy_n(text.begin(),
                        static_cast<std::ptrdiff_t>(kept),
                        std::next(m_buffer.begin(), static_cast<std::ptrdiff_t>(m_size)));
    m_size += kept;
    if (kept < text.size())
    {
        m_isCut = true;
        std::ranges::copy(CUT_MARK, std::prev(m_buffer.end(), std::ssize(CUT_MARK)));
    }
}

void TextWriter::appendSigned(std::int64_t value) noexcept
{
    auto magnitude = static_cast<std::uint64_t>(value);
    if (value < 0)
    {
        appendText("-");
        // Unsigned, since the opposite of the lowest value does not exist
        magnitude = 0 - magnitude;
    }
    appendUnsigned(magnitude);
}

void TextWriter::appendUnsigned(std::uint64_t value) noexcept
{
    std::array<char, DIGITS_SIZE> buffer{};
    appendText(toDigits(value, buffer));
}

void TextWriter::appendFloat(double value, unsigned decimals) noexcept
{
    if (std::isnan(value))
    {
        appendText("nan");
        return;
    }
    if (std::isinf(value))
    {
        appendText(value < 0 ? "-inf" : "inf");
        return;
    }
    if (std::fabs(value) >= FLOAT_LIMIT)
    {
        appendText(value < 0 ? "<=-1e15" : ">=1e15");
        return;
    }
    std::uint64_t scale = 1;
    for (unsigned i = 0; i < decimals; ++i)
    {
        scale *= DECIMAL_BASE;
    }
    const Decimal rounded = roundTo(std::fabs(value), scale);
    if (value < 0 && (rounded.units != 0 || rounded.decimals != 0))
    {
        appendText("-");
    }
    appendUnsigned(rounded.units);
    if (decimals == 0)
    {
        return;
    }
    appendText(".");
    std::array<char, DIGITS_SIZE> buffer{};
    const std::string_view digits = toDigits(rounded.decimals, buffer);
    std::string_view padding = ZEROS;
    padding.remove_suffix(ZEROS.size() - (decimals - digits.size()));
    appendText(padding);
    appendText(digits);
}

std::string_view TextWriter::view() const noexcept
{
    return {m_buffer.data(), m_size};
}

// NOLINTNEXTLINE(readability-identifier-naming)
void TextWriter::push_back(char value) noexcept
{
    appendText({&value, 1});
}

} // namespace act::logger
