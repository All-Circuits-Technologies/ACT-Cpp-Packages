// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace act::logger
{

/** @brief What ends a cut text */
inline constexpr std::string_view CUT_MARK{"..."};

/**
 * @brief Writes a text in a buffer it does not own
 *
 * What does not fit is cut: the text then ends with CUT_MARK, and nothing more is written.
 *
 * @note Not a template, so that the texts of every length share its code.
 */
class TextWriter
{
    /* ## Constructors */
  public:
    /**
     * @brief Build an empty text
     * @param buffer Where it is written, of the size of CUT_MARK at least; must outlive the writer
     */
    explicit TextWriter(std::span<char> buffer) noexcept;

    /* ## Methods (members, then non-members) */
  public:
    /** @brief Add a text */
    void appendText(std::string_view text) noexcept;

    /** @brief Add an integer, in decimal */
    void appendSigned(std::int64_t value) noexcept;

    /** @brief Add an integer, in decimal */
    void appendUnsigned(std::uint64_t value) noexcept;

    /** @brief Decimals of a float, unless a format chooses them */
    static constexpr unsigned DEFAULT_DECIMALS = 3;

    /**
     * @brief Add a float, rounded as std::format does
     * @param value The float; from 1e15, it is written `>=1e15` or `<=-1e15`
     * @param decimals The number of decimals, 9 at most
     */
    void appendFloat(double value, unsigned decimals = DEFAULT_DECIMALS) noexcept;

    /** @brief Get what was written */
    [[nodiscard]] std::string_view view() const noexcept;

    /* ## Use by std::back_insert_iterator */
  public:
    /** @brief The type of what push_back() takes */
    using value_type = char; // NOLINT(readability-identifier-naming)

    /** @brief Add a character */
    void push_back(char value) noexcept; // NOLINT(readability-identifier-naming)

    /* ## Data members */
  private:
    /** @brief Where the text is written */
    std::span<char> m_buffer;

    /** @brief Number of characters written */
    std::size_t m_size = 0;

    /** @brief True once a text did not fit */
    bool m_isCut = false;
};

} // namespace act::logger
