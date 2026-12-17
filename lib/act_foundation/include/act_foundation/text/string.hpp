// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <string_view>

namespace act::foundation
{

/**
 * @brief Text of at most N characters, stored in the object, without heap
 *
 * What does not fit is cut, and isCut() tells it.
 *
 * @note A character is a char: a cut can split a UTF-8 sequence. The text is not null-terminated.
 */
template <std::size_t N>
class String
{
    /* ## Constructors */
  public:
    /** @brief Build an empty text */
    constexpr String() = default;

    /**
     * @brief Build from a copy of a text
     * @param text The text, cut if it does not fit
     */
    constexpr explicit String(std::string_view text)
    {
        append(text);
    }

    /* ## Methods (members, then non-members) */
  public:
    /**
     * @brief Add a text at the end
     * @param text The text, cut if it does not fit
     * @return This string
     */
    constexpr String &append(std::string_view text)
    {
        // Not substr(), which may throw: an unoptimised build would link it
        const std::size_t kept = std::min(text.size(), N - m_size);
        std::ranges::copy_n(text.begin(),
                            static_cast<std::ptrdiff_t>(kept),
                            std::next(m_data.begin(), static_cast<std::ptrdiff_t>(m_size)));
        m_size += kept;
        m_isCut = m_isCut || kept < text.size();
        return *this;
    }

    /** @brief Empty the text and reset isCut() */
    constexpr void clear()
    {
        m_size = 0;
        m_isCut = false;
    }

    /**
     * @brief Get the text
     * @return A view of this object, valid as long as it lives and does not change
     */
    [[nodiscard]] constexpr std::string_view view() const
    {
        return {m_data.data(), m_size};
    }

    /** @brief Same as view(), implicit so that a String is passed where a view is expected */
    // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions)
    constexpr operator std::string_view() const
    {
        return view();
    }

    /**
     * @brief Get the number of characters
     * @return The size, N at most
     */
    [[nodiscard]] constexpr std::size_t size() const
    {
        return m_size;
    }

    /**
     * @brief Tell if the text has no character
     * @return True if empty
     */
    [[nodiscard]] constexpr bool empty() const
    {
        return m_size == 0;
    }

    /**
     * @brief Tell if a text did not fit since the construction or the last clear()
     * @return True if characters were lost
     */
    [[nodiscard]] constexpr bool isCut() const
    {
        return m_isCut;
    }

    /* ## Data members */
  private:
    /** @brief Characters, meaningful up to m_size */
    std::array<char, N> m_data{};

    /** @brief Number of characters used in m_data */
    std::size_t m_size = 0;

    /** @brief True once a text did not fit */
    bool m_isCut = false;
};

} // namespace act::foundation

namespace act
{

/** @brief Short name of act::foundation::String */
template <std::size_t N>
using string = foundation::String<N>;

} // namespace act
