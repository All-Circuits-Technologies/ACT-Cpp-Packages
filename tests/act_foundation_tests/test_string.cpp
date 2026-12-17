// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_string.cpp
 * @brief Unit tests for String: the cut of a text that does not fit, what append and clear do to
 *        it, the conversion to std::string_view and the use at compile time.
 */

#include "act_foundation/text/string.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace act::foundation
{
namespace
{

    std::size_t LengthOf(std::string_view text)
    {
        return text.size();
    }

    TEST(StringTest, IsEmptyByDefault)
    {
        const act::string<5> text;

        EXPECT_TRUE(text.empty());
        EXPECT_EQ(text.size(), 0U);
        EXPECT_EQ(text.view(), "");
        EXPECT_FALSE(text.isCut());
    }

    TEST(StringTest, KeepsATextThatFits)
    {
        const act::string<5> text("motor");

        EXPECT_EQ(text.view(), "motor");
        EXPECT_EQ(text.size(), 5U);
        EXPECT_FALSE(text.empty());
        EXPECT_FALSE(text.isCut());
    }

    TEST(StringTest, CutsATextThatDoesNotFit)
    {
        const act::string<5> text("motors");

        EXPECT_EQ(text.view(), "motor");
        EXPECT_TRUE(text.isCut());
    }

    TEST(StringTest, AppendsUntilFull)
    {
        act::string<8> text("motor");

        EXPECT_EQ(text.append("/").append("left").view(), "motor/le");
        EXPECT_TRUE(text.isCut());
    }

    TEST(StringTest, StaysCutAfterAnotherAppend)
    {
        act::string<5> text("motors");

        text.append("");

        EXPECT_EQ(text.view(), "motor");
        EXPECT_TRUE(text.isCut());
    }

    TEST(StringTest, ClearForgetsTheTextAndTheCut)
    {
        act::string<5> text("motors");

        text.clear();

        EXPECT_TRUE(text.empty());
        EXPECT_FALSE(text.isCut());
        EXPECT_EQ(text.append("led").view(), "led");
    }

    TEST(StringTest, IsReceivedAsStringView)
    {
        const act::string<8> text("motor");

        EXPECT_EQ(LengthOf(text), 5U);
    }

    TEST(StringTest, OutlivesItsSource)
    {
        act::string<32> text;
        {
            const std::string source("a text too long for the small buffer");
            text = act::string<32>(source);
        }

        EXPECT_EQ(text.view(), "a text too long for the small bu");
    }

    TEST(StringTest, WorksAtCompileTime)
    {
        static constexpr act::string<8> TEXT = act::string<8>("motor").append("/left");

        static_assert(TEXT.view() == "motor/le");
        static_assert(TEXT.isCut());
    }

} // namespace
} // namespace act::foundation
