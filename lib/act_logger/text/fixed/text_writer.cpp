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

    /** @brief The zeros that pad the decimals of a float: as many as the decimals written */
    constexpr std::string_view ZEROS{"000"};

    /** @brief 10^ZEROS.size(): a float is written as an integer count of these parts */
    constexpr std::uint64_t FLOAT_SCALE = 1000;

    /** @brief Below this magnitude, a float times FLOAT_SCALE fits in 64 bits */
    constexpr double FLOAT_LIMIT = 1e15;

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

void TextWriter::appendFloat(double value) noexcept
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
    const auto scaled = static_cast<std::uint64_t>(
        std::llround(std::fabs(value) * static_cast<double>(FLOAT_SCALE)));
    if (value < 0 && scaled != 0)
    {
        appendText("-");
    }
    appendUnsigned(scaled / FLOAT_SCALE);
    appendText(".");
    std::array<char, DIGITS_SIZE> buffer{};
    const std::string_view decimals = toDigits(scaled % FLOAT_SCALE, buffer);
    std::string_view padding = ZEROS;
    padding.remove_suffix(decimals.size());
    appendText(padding);
    appendText(decimals);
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
