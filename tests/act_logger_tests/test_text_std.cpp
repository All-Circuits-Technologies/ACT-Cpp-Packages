// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_text_std.cpp
 * @brief Unit tests for the std text engine alone: no limit, the types of the standard streams, and
 *        what is left when one throws.
 */

#include "act_logger/text.hpp"

#include <filesystem>
#include <format>
#include <ios>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    struct Throwing
    {
    };

    std::ostream &operator<<(std::ostream &stream, const Throwing & /*value*/)
    {
        stream << "a";
        throw std::runtime_error("operator<<");
    }

    struct Failing
    {
    };

    std::ostream &operator<<(std::ostream &stream, const Failing & /*value*/)
    {
        stream.setstate(std::ios_base::failbit);
        return stream;
    }

} // namespace
} // namespace act::logger

template <>
struct std::formatter<act::logger::Throwing>
{
    // NOLINTNEXTLINE(readability-identifier-naming)
    static constexpr auto parse(std::format_parse_context &context)
    {
        return context.begin();
    }

    // NOLINTNEXTLINE(readability-identifier-naming)
    static std::format_context::iterator format(const act::logger::Throwing & /*value*/,
                                                std::format_context & /*context*/)
    {
        throw std::runtime_error("format");
    }
};

namespace act::logger
{
namespace
{

    TEST(TextStdTest, KeepsWhatCameBeforeAThrow)
    {
        MessageText text;

        EXPECT_NO_THROW(text.append(Throwing{}));
        EXPECT_EQ(text.view(), "a");

        text.append("b");
        EXPECT_EQ(text.view(), "ab");
    }

    TEST(TextStdTest, WritesAfterAFailureOfTheStream)
    {
        MessageText text;

        text.append(Failing{});
        text.append("a");
        text.append(Failing{});
        text.getStream() << "b";
        text.getStream().setstate(std::ios_base::badbit);
        text.append("c");

        EXPECT_EQ(text.view(), "abc");
    }

    TEST(TextStdTest, LetsNoExceptionOfAFormatOut)
    {
        MessageText text;

        text.append("a");
        EXPECT_NO_THROW(text.format("{}", Throwing{}));
        text.append("b");

        EXPECT_EQ(text.view(), "ab");
    }

    TEST(TextStdTest, HasNoLimit)
    {
        const std::string longText(100'000, 'x');
        MessageText appended;
        MessageText formatted;

        appended.append(longText);
        formatted.format("{}", longText);

        EXPECT_EQ(appended.view(), longText);
        EXPECT_EQ(formatted.view(), longText);
    }

    TEST(TextStdTest, WritesStandardStreams)
    {
        const std::filesystem::path path{"/tmp/a b"};
        std::ostringstream expected;
        expected << path << std::hex << 255 << '\n' << 1.5;
        MessageText text;

        text.append(path);
        text.append(std::hex);
        text.append(255);
        text.append(std::endl);
        text.getStream() << 1.5;

        EXPECT_EQ(text.view(), expected.view());
    }

} // namespace
} // namespace act::logger
