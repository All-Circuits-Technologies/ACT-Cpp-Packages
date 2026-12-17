// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_text.cpp
 * @brief Unit tests for what both text engines write the same way, appended or formatted.
 */

#include "act_logger/text.hpp"

#include <act_foundation/text/string.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    template <typename T>
    std::string Appended(const T &value)
    {
        MessageText text;
        text.append(value);
        return std::string{text.view()};
    }

    template <typename T>
    std::string Formatted(const T &value)
    {
        MessageText text;
        text.format("{}", value);
        return std::string{text.view()};
    }

    /** @brief Check a value through append() and through format() */
    template <typename T>
    void ExpectWritten(const T &value, std::string_view expected)
    {
        EXPECT_EQ(Appended(value), expected);
        EXPECT_EQ(Formatted(value), expected);
    }

    TEST(TextTest, IsEmptyByDefault)
    {
        const MessageText text;

        EXPECT_EQ(text.view(), "");
    }

    TEST(TextTest, WritesTexts)
    {
        std::array<char, 6> buffer{'m', 'o', 't', 'o', 'r', '\0'};
        // NOLINTNEXTLINE(misc-const-correctness): the type is what is tested
        char *chars = buffer.data();

        ExpectWritten("motor", "motor");
        ExpectWritten(chars, "motor");
        ExpectWritten(static_cast<const char *>(chars), "motor");
        ExpectWritten(std::string_view{"motors"}.substr(0, 5), "motor");
        ExpectWritten(act::string<8>("motor"), "motor");
        ExpectWritten(std::string{"motor"}, "motor");
    }

    TEST(TextTest, WritesANullPointerAsText)
    {
        const char *null = nullptr;

        ExpectWritten(null, "(null)");
    }

    TEST(TextTest, WritesIntegers)
    {
        ExpectWritten(std::numeric_limits<std::int64_t>::min(), "-9223372036854775808");
        ExpectWritten(std::numeric_limits<std::int64_t>::max(), "9223372036854775807");
        ExpectWritten(std::numeric_limits<std::uint64_t>::max(), "18446744073709551615");
        ExpectWritten(0, "0");
        ExpectWritten(-1, "-1");
        ExpectWritten(std::int16_t{-300}, "-300");
        ExpectWritten(42UL, "42");
    }

    TEST(TextTest, WritesSmallIntegers)
    {
        ExpectWritten(std::uint8_t{65}, "65");
        ExpectWritten(std::int8_t{-1}, "-1");
    }

    TEST(TextTest, WritesCharAndBool)
    {
        ExpectWritten('A', "A");
        ExpectWritten(true, "true");
        ExpectWritten(false, "false");
    }

    TEST(TextTest, WritesAVolatileAsItsType)
    {
        const volatile int integer = -1;
        const volatile std::uint8_t byte = 65;
        const volatile bool boolean = true;
        const volatile char character = 'A';
        const volatile float real = 1.5F;

        ExpectWritten(integer, "-1");
        ExpectWritten(byte, "65");
        ExpectWritten(boolean, "true");
        ExpectWritten(character, "A");
        MessageText text;
        text.format("{:.1f}", real);
        EXPECT_EQ(text.view(), "1.5");
    }

    TEST(TextTest, WritesHexadecimal)
    {
        MessageText text;

        text.format("{:x} {:#x} {:06}", 255, 255, 42);

        EXPECT_EQ(text.view(), "ff 0xff 000042");
    }

    TEST(TextTest, PadsValues)
    {
        MessageText text;

        text.format("[{:5}][{:5}][{:<5}][{:>5}][{:*^5}]", 42, "ab", 42, "ab", 'c');

        EXPECT_EQ(text.view(), "[   42][ab   ][42   ][   ab][**c**]");
    }

    TEST(TextTest, BracesInATextAreOrdinary)
    {
        EXPECT_EQ(Appended(R"({"a":1})"), R"({"a":1})");
        EXPECT_EQ(Formatted("{}"), "{}");
    }

    TEST(TextTest, WritesOneAfterTheOther)
    {
        MessageText text;

        text.append("v ");
        text.format("{}-{}", 1, "x");
        text.append(' ');
        text.append(2);

        EXPECT_EQ(text.view(), "v 1-x 2");
    }

} // namespace
} // namespace act::logger
