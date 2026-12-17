// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_text_fixed.cpp
 * @brief Unit tests for the fixed text engine alone: the cut of a long text, the floats, and the
 *        types it refuses.
 */

#include "act_logger/text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <ios>
#include <limits>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>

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

    /** @brief A literal given to a template */
    template <std::size_t N>
    struct Literal
    {
        // NOLINTNEXTLINE(*-avoid-c-arrays,google-explicit-constructor,hicpp-explicit-conversions)
        consteval Literal(const char (&text)[N])
        {
            std::ranges::copy(text, chars.begin());
        }

        std::array<char, N> chars{};
    };

    /** @brief True when the format builds: its check is a constant expression only then */
    template <Literal TEXT, typename... TArgs>
    concept FormatBuilds = requires {
        typename std::bool_constant<(static_cast<void>(Format<TArgs...>{TEXT.chars.data()}), true)>;
    };

    // What ETL checks
    static_assert(FormatBuilds<"v {}", int>);
    static_assert(!FormatBuilds<"{:d}", std::string_view>);

    // A width or a precision taken from an argument
    static_assert(!FormatBuilds<"{:{}}", int, int>);
    static_assert(!FormatBuilds<"{0:{1}}", int, int>);
    static_assert(!FormatBuilds<"{:*>{}}", int, int>);
    static_assert(!FormatBuilds<"{:.{}}", std::string_view, int>);
    static_assert(!FormatBuilds<"{} {{}} {:{}}", int, int, int>);
    static_assert(!FormatBuilds<"{:.{}f}", double, int>);
    static_assert(FormatBuilds<"{:5}", int>);
    static_assert(FormatBuilds<"{:.3}", std::string_view>);
    static_assert(FormatBuilds<"{{{}}} {{:{}}}", int, int>);

    // Zeros beyond a width of 10
    static_assert(!FormatBuilds<"{:011}", int>);
    static_assert(!FormatBuilds<"{:011}", std::int64_t>);
    static_assert(!FormatBuilds<"{:+#016x}", int>);
    static_assert(!FormatBuilds<"{:*<012}", int>);
    static_assert(!FormatBuilds<"{:<012}", int>);
    static_assert(!FormatBuilds<"{1:012}", int, int>);
    static_assert(!FormatBuilds<"{:02} {:012}", int, int>);
    static_assert(FormatBuilds<"{:010}", int>);
    static_assert(FormatBuilds<"{:08x}", int>);
    static_assert(FormatBuilds<"{:#010x}", int>);
    static_assert(FormatBuilds<"{:20}", int>);
    static_assert(FormatBuilds<"{:0>20}", int>, "0 is the fill character");
    static_assert(FormatBuilds<"{:+20}", int>);
    static_assert(FormatBuilds<"{} 012", int>);

    // An alignment character used as the fill
    static_assert(!FormatBuilds<"{:<<5}", int>);
    static_assert(!FormatBuilds<"{:>>5}", int>);
    static_assert(!FormatBuilds<"{:^<5}", std::string_view>);
    static_assert(FormatBuilds<"{:<5}", int>);
    static_assert(FormatBuilds<"{:-<5}", int>);

    // A width longer than a message
    static_assert(!FormatBuilds<"{:161}", int>);
    static_assert(!FormatBuilds<"{:*>1000000000}", std::string_view>);
    static_assert(FormatBuilds<"{:160}", int>);

    // A number written as a character
    static_assert(!FormatBuilds<"{:c}", int>);
    static_assert(!FormatBuilds<"{:>5c}", std::uint8_t>);
    static_assert(!FormatBuilds<"{:c}", bool>);
    static_assert(FormatBuilds<"{:c}", char> && FormatBuilds<"{0:c} {1:d}", char, int>);
    static_assert(FormatBuilds<"{:c<5}", int>, "c is the fill character");

    // Only the decimals of a float can be chosen
    static_assert(FormatBuilds<"{}", double> && FormatBuilds<"{:}", float>);
    static_assert(FormatBuilds<"{:f}", double> && FormatBuilds<"{1:.2f} {0}", int, float>);
    static_assert(FormatBuilds<"{:.0f}", double> && FormatBuilds<"{:.9f}", long double>);
    static_assert(!FormatBuilds<"{:.10f}", double> && !FormatBuilds<"{:.f}", double>);
    static_assert(!FormatBuilds<"{:.2}", double> && !FormatBuilds<"{:.2F}", double>);
    static_assert(!FormatBuilds<"{:g}", double> && !FormatBuilds<"{:G}", double>);
    static_assert(!FormatBuilds<"{:e}", double> && !FormatBuilds<"{:a}", double>);
    static_assert(!FormatBuilds<"{:8.2f}", double> && !FormatBuilds<"{:08.2f}", double>);
    static_assert(!FormatBuilds<"{:+.2f}", double> && !FormatBuilds<"{:<f}", double>);
    static_assert(!FormatBuilds<"{:.2f}", int>);

    template <typename... TArgs>
    std::string Formatted(const Format<TArgs...> &format, const TArgs &...args)
    {
        MessageText text;
        text.format(format, args...);
        return std::string{text.view()};
    }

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

    TEST(TextFixedTest, PadsWithZerosUpToTheWidthAccepted)
    {
        MessageText text;

        text.format("{:010} {:010} {:0>12}",
                    std::numeric_limits<std::uint32_t>::max(),
                    std::int64_t{42},
                    42);

        EXPECT_EQ(text.view(), "4294967295 0000000042 000000000042");
    }

    TEST(TextFixedTest, FormatsFloats)
    {
        EXPECT_EQ(Formatted("{}", 1.5), "1.500");
        EXPECT_EQ(Formatted("{:f}", -1.5F), "-1.500000");
        EXPECT_EQ(Formatted("{:.2f}", 1.5L), "1.50");
        EXPECT_EQ(Formatted("{:.3f}", 0.9996), "1.000");
        EXPECT_EQ(Formatted("{:.2f}", -0.001), "0.00");
    }

    TEST(TextFixedTest, FormatsFloatsAmongOtherValues)
    {
        EXPECT_EQ(Formatted("{{{}}} {:.1f} }}{:#x}, {:>4}", "a", 2.25, 255, 'c'),
                  "{a} 2.2 }0xff,    c");
        EXPECT_EQ(Formatted("{2} {1:.1f} {0:x} {1} {2}", 255, 1.5, true), "true 1.5 ff 1.500 true");
        EXPECT_EQ(Formatted("no field of {:.0f}", 1.0), "no field of 1");
    }

    TEST(TextFixedTest, FormatsTheLimitsOfTheFloats)
    {
        EXPECT_EQ(Formatted("{:.2f}", std::numeric_limits<double>::quiet_NaN()), "nan");
        EXPECT_EQ(Formatted("{:.2f}", std::numeric_limits<double>::infinity()), "inf");
        EXPECT_EQ(Formatted("{:.2f}", -std::numeric_limits<double>::infinity()), "-inf");
        EXPECT_EQ(Formatted("{:f}", 2e19), ">=1e15");
        EXPECT_EQ(Formatted("{}", 1e300), ">=1e15");
        EXPECT_EQ(Formatted("{:.9f}", -1e300), "<=-1e15");
    }

    /** @brief Check every number of decimals against std::format */
    void ExpectAsStandard(double value)
    {
        EXPECT_EQ(
            Formatted("{:.0f} {:.1f} {:.2f} {:.3f} {:.4f}", value, value, value, value, value),
            std::format("{:.0f} {:.1f} {:.2f} {:.3f} {:.4f}", value, value, value, value, value));
        EXPECT_EQ(
            Formatted("{:.5f} {:.6f} {:.7f} {:.8f} {:.9f}", value, value, value, value, value),
            std::format("{:.5f} {:.6f} {:.7f} {:.8f} {:.9f}", value, value, value, value, value));
    }

    TEST(TextFixedTest, RoundsFloatsAsStandard)
    {
        // With both neighbours of each: 2.5 is a tie, and 0.05 is written by none exactly
        for (const double value : {0.05,
                                   0.15,
                                   0.5,
                                   0.9996,
                                   1.0,
                                   1.005,
                                   2.5,
                                   3.5,
                                   9.5,
                                   99.995,
                                   0.0625,
                                   1e-9,
                                   5e-10,
                                   100.0,
                                   123456789.987654321,
                                   999999999999999.9})
        {
            for (const double near :
                 {std::nextafter(value, 0.0), value, std::nextafter(value, 1e300)})
            {
                if (near < 1e15)
                {
                    ExpectAsStandard(near);
                }
            }
        }
        ExpectAsStandard(0.0);
        ExpectAsStandard(-2.5);
        ExpectAsStandard(-99.995);
    }

} // namespace
} // namespace act::logger
