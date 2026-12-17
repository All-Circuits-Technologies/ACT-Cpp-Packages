// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_text_fixed.cpp
 * @brief Unit tests for the fixed text engine alone: the cut of a long text, the floats, and the
 *        types it refuses.
 */

#include "act_logger/text.hpp"

#include <ios>
#include <limits>
#include <ostream>
#include <string>

#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    struct OnlyStreamable
    {
    };

    [[maybe_unused]] std::ostream &operator<<(std::ostream &stream,
                                              const OnlyStreamable & /*value*/)
    {
        return stream;
    }

    enum class Color
    {
        RED
    };

    template <typename T>
    concept CanAppend = requires(MessageText text, const T &value) { text.append(value); };

    template <typename T>
    concept CanFormat = requires(MessageText text, const T &value) { text.format("{}", value); };

    static_assert(CanAppend<int> && CanFormat<int>);
    static_assert(!CanAppend<OnlyStreamable> && !CanFormat<OnlyStreamable>);
    static_assert(!CanAppend<Color> && !CanFormat<Color>);
    static_assert(!CanAppend<int *>, "A pointer must not be written as a bool");
    static_assert(!CanAppend<std::ios_base &(std::ios_base &)>, "std::hex");

    std::string Appended(double value)
    {
        MessageText text;
        text.append(value);
        return std::string{text.view()};
    }

    TEST(TextFixedTest, CutsALongText)
    {
        const std::string fits(160, 'x');
        const std::string tooLong(161, 'x');
        const std::string cut = std::string(157, 'x') + "...";
        MessageText appended;
        MessageText formatted;

        appended.append(fits);
        formatted.format("{}", fits);
        EXPECT_EQ(appended.view(), fits);
        EXPECT_EQ(formatted.view(), fits);

        MessageText appendedCut;
        MessageText formattedCut;
        appendedCut.append(tooLong);
        formattedCut.format("{}", tooLong);
        EXPECT_EQ(appendedCut.view(), cut);
        EXPECT_EQ(formattedCut.view(), cut);
    }

    TEST(TextFixedTest, CutsATextWrittenInPieces)
    {
        BasicText<8> text;

        text.append("1234567");
        text.append(8);
        EXPECT_EQ(text.view(), "12345678");

        text.append("");
        EXPECT_EQ(text.view(), "12345678");

        text.append('9');
        EXPECT_EQ(text.view(), "12345...");

        text.append("x");
        text.format("{}", 1);
        EXPECT_EQ(text.view(), "12345...");
    }

    TEST(TextFixedTest, WritesFloats)
    {
        EXPECT_EQ(Appended(1.5), "1.500");
        EXPECT_EQ(Appended(-1.5), "-1.500");
        EXPECT_EQ(Appended(0.0), "0.000");
        EXPECT_EQ(Appended(0.05), "0.050");
        EXPECT_EQ(Appended(0.9996), "1.000");
        EXPECT_EQ(Appended(-0.0001), "0.000");

        MessageText text;
        text.append(1.5F);
        EXPECT_EQ(text.view(), "1.500");
    }

    TEST(TextFixedTest, WritesTheLimitsOfTheFloats)
    {
        EXPECT_EQ(Appended(std::numeric_limits<double>::quiet_NaN()), "nan");
        EXPECT_EQ(Appended(std::numeric_limits<double>::infinity()), "inf");
        EXPECT_EQ(Appended(-std::numeric_limits<double>::infinity()), "-inf");
        EXPECT_EQ(Appended(123'456'789'012.5), "123456789012.500");
        EXPECT_EQ(Appended(1e15), ">=1e15");
        EXPECT_EQ(Appended(-1e15), "<=-1e15");
    }

    TEST(TextFixedTest, FormatsFloats)
    {
        MessageText text;

        text.format("{}", 1.5);

        EXPECT_EQ(text.view(), "1.5");
    }

} // namespace
} // namespace act::logger
