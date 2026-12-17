// SPDX-FileCopyrightText: 2026 Ghislain Mangé <ghislain.mange@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_integer_util.cpp
 * @brief Unit tests of IntegerUtil.
 *
 * Covers the checked cast of an integer to another integer type: a value which fits is converted,
 * limits included, whatever the signedness and the width of the two types; a value which does not
 * fit is refused, above or below the range of the target type, instead of wrapping like a
 * static_cast; the cast is usable in a constant expression; and bool and the character types are
 * refused at compile time.
 *
 * Covers the reading of an unsigned integer from hexadecimal digits: the digits of either case are
 * read, leading zeros included, up to the largest value of the type; an empty string, a character
 * which is not a digit anywhere in the string, a prefix, a sign, a space, or a number above the
 * type are refused; only the given view is read; and a type which is not unsigned is refused at
 * compile time.
 *
 * Covers the conversion of a double to an integer type: a whole number which fits is converted,
 * limits included, whatever the signedness and the width of the type; a number with a fractional
 * part, out of the range of the type, NaN or an infinity is refused, instead of being truncated or
 * left undefined like a static_cast does; the limits of the 64-bit types are exact, though their
 * largest value is not a double; the conversion is usable in a constant expression; and bool and
 * the character types are refused at compile time.
 */

#include "act_num/integer_util.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace act::num::IntegerUtil
{
namespace
{

    constexpr std::uint32_t UINT32_HIGHEST{std::numeric_limits<std::uint32_t>::max()};

    constexpr std::int8_t INT8_HIGHEST{std::numeric_limits<std::int8_t>::max()};
    constexpr std::int8_t INT8_LOWEST{std::numeric_limits<std::int8_t>::lowest()};

    /** @brief Tell whether CheckedCast<To>() compiles for a value of the type From */
    template <typename To, typename From>
    concept CanCheckedCast = requires(From value) { CheckedCast<To>(value); };

    /** @brief Tell whether FromHexString<To>() compiles */
    template <typename To>
    concept CanFromHexString = requires(std::string_view hex) { FromHexString<To>(hex); };

    /** @brief 2^32: the first number above the range of a 32-bit unsigned type */
    constexpr double TWO_POW_32{4294967296.0};

    /** @brief A number with a fractional part */
    constexpr double FRACTIONAL{2.5};

    /** @brief 2^63 and 2^64: the doubles which the largest values of the 64-bit types give */
    constexpr double TWO_POW_63{9223372036854775808.0};
    constexpr double TWO_POW_64{18446744073709551616.0};

    /** @brief Tell whether FromDouble<To>() compiles */
    template <typename To>
    concept CanFromDouble = requires(double value) { FromDouble<To>(value); };

    TEST(IntegerUtilTest, CheckedCastKeepsAValueWhichFitsTheTargetType)
    {
        const std::uint64_t value{UINT32_HIGHEST / 2U};

        EXPECT_EQ(CheckedCast<std::uint32_t>(value),
                  std::optional<std::uint32_t>{UINT32_HIGHEST / 2U});
        EXPECT_EQ(CheckedCast<std::uint32_t>(std::uint64_t{0U}), std::optional<std::uint32_t>{0U});
    }

    TEST(IntegerUtilTest, CheckedCastKeepsTheLargestValueOfTheTargetType)
    {
        const std::uint64_t largest{UINT32_HIGHEST};

        EXPECT_EQ(CheckedCast<std::uint32_t>(largest),
                  std::optional<std::uint32_t>{UINT32_HIGHEST});
    }

    TEST(IntegerUtilTest, CheckedCastRefusesAValueAboveTheTargetType)
    {
        const std::uint64_t aboveLargest{std::uint64_t{UINT32_HIGHEST} + 1U};

        EXPECT_FALSE(CheckedCast<std::uint32_t>(aboveLargest).has_value());
        EXPECT_FALSE(
            CheckedCast<std::uint32_t>(std::numeric_limits<std::uint64_t>::max()).has_value());

        /* The premise: a static_cast wraps this value around to a valid one */
        EXPECT_EQ(static_cast<std::uint32_t>(aboveLargest), 0U);
    }

    TEST(IntegerUtilTest, CheckedCastRefusesANegativeValueForAnUnsignedTargetType)
    {
        EXPECT_FALSE(CheckedCast<std::uint32_t>(std::int64_t{-1}).has_value());
        EXPECT_FALSE(
            CheckedCast<std::uint32_t>(std::numeric_limits<std::int64_t>::lowest()).has_value());
        EXPECT_FALSE(CheckedCast<std::uint64_t>(std::int32_t{-1}).has_value());
        EXPECT_FALSE(CheckedCast<std::uint64_t>(INT8_LOWEST).has_value());
    }

    TEST(IntegerUtilTest, CheckedCastConvertsASignedValueToAnUnsignedTargetTypeWhenItFits)
    {
        const std::int64_t value{UINT32_HIGHEST / 2U};

        EXPECT_EQ(CheckedCast<std::uint32_t>(value),
                  std::optional<std::uint32_t>{UINT32_HIGHEST / 2U});
        EXPECT_EQ(CheckedCast<std::uint32_t>(std::int64_t{0}), std::optional<std::uint32_t>{0U});
        EXPECT_EQ(CheckedCast<std::uint32_t>(std::int64_t{UINT32_HIGHEST}),
                  std::optional<std::uint32_t>{UINT32_HIGHEST});
        EXPECT_FALSE(CheckedCast<std::uint32_t>(std::int64_t{UINT32_HIGHEST} + 1).has_value());
    }

    TEST(IntegerUtilTest, CheckedCastRespectsBothLimitsOfASignedTargetType)
    {
        const std::int32_t highest{INT8_HIGHEST};
        const std::int32_t lowest{INT8_LOWEST};

        EXPECT_EQ(CheckedCast<std::int8_t>(highest), std::optional<std::int8_t>{INT8_HIGHEST});
        EXPECT_EQ(CheckedCast<std::int8_t>(lowest), std::optional<std::int8_t>{INT8_LOWEST});
        EXPECT_FALSE(CheckedCast<std::int8_t>(highest + 1).has_value());
        EXPECT_FALSE(CheckedCast<std::int8_t>(lowest - 1).has_value());
    }

    TEST(IntegerUtilTest, CheckedCastRefusesAnUnsignedValueAboveASignedTargetType)
    {
        const std::uint64_t aboveLargest{std::uint64_t{std::numeric_limits<std::int64_t>::max()} +
                                         1U};

        EXPECT_FALSE(CheckedCast<std::int64_t>(aboveLargest).has_value());
        EXPECT_FALSE(
            CheckedCast<std::int64_t>(std::numeric_limits<std::uint64_t>::max()).has_value());
        EXPECT_EQ(CheckedCast<std::int64_t>(aboveLargest - 1U),
                  std::optional<std::int64_t>{std::numeric_limits<std::int64_t>::max()});
    }

    TEST(IntegerUtilTest, CheckedCastKeepsEveryValueOfTheSameType)
    {
        constexpr std::int32_t LARGEST{std::numeric_limits<std::int32_t>::max()};
        constexpr std::int32_t LOWEST{std::numeric_limits<std::int32_t>::lowest()};

        EXPECT_EQ(CheckedCast<std::int32_t>(LARGEST), std::optional<std::int32_t>{LARGEST});
        EXPECT_EQ(CheckedCast<std::int32_t>(LOWEST), std::optional<std::int32_t>{LOWEST});
        EXPECT_EQ(CheckedCast<std::int32_t>(std::int32_t{0}), std::optional<std::int32_t>{0});
    }

    TEST(IntegerUtilTest, CheckedCastWidensWithoutLoss)
    {
        EXPECT_EQ(CheckedCast<std::int64_t>(INT8_LOWEST), std::optional<std::int64_t>{INT8_LOWEST});
        EXPECT_EQ(CheckedCast<std::int64_t>(UINT32_HIGHEST),
                  std::optional<std::int64_t>{UINT32_HIGHEST});
        EXPECT_EQ(CheckedCast<std::uint64_t>(UINT32_HIGHEST),
                  std::optional<std::uint64_t>{UINT32_HIGHEST});
    }

    TEST(IntegerUtilTest, CheckedCastIsUsableInAConstantExpression)
    {
        static_assert(CheckedCast<std::uint32_t>(std::uint64_t{UINT32_HIGHEST}).has_value());
        static_assert(!CheckedCast<std::uint32_t>(std::uint64_t{UINT32_HIGHEST} + 1U).has_value());
        static_assert(!CheckedCast<std::uint32_t>(std::int64_t{-1}).has_value());
        static_assert(CheckedCast<std::int8_t>(std::int32_t{INT8_LOWEST}).value() == INT8_LOWEST);
        static_assert(noexcept(CheckedCast<std::uint8_t>(std::int32_t{0})));

        constexpr std::optional<std::uint32_t> converted{
            CheckedCast<std::uint32_t>(std::uint64_t{UINT32_HIGHEST})};
        EXPECT_EQ(converted, std::optional<std::uint32_t>{UINT32_HIGHEST});
    }

    TEST(IntegerUtilTest, CheckedCastRefusesBoolAndTheCharacterTypesAtCompileTime)
    {
        /* The integer types stay accepted, 8 bits wide ones included */
        static_assert(CanCheckedCast<std::uint32_t, std::uint64_t>);
        static_assert(CanCheckedCast<std::uint8_t, std::int8_t>);
        static_assert(CanCheckedCast<std::int8_t, std::uint8_t>);

        static_assert(!CanCheckedCast<std::uint32_t, bool>);
        static_assert(!CanCheckedCast<bool, std::uint32_t>);
        static_assert(!CanCheckedCast<std::uint32_t, char>);
        static_assert(!CanCheckedCast<char, std::uint32_t>);
        static_assert(!CanCheckedCast<std::uint32_t, wchar_t>);
        static_assert(!CanCheckedCast<std::uint32_t, char8_t>);
        static_assert(!CanCheckedCast<std::uint32_t, char16_t>);
        static_assert(!CanCheckedCast<char32_t, std::uint32_t>);
        static_assert(!CanCheckedCast<const std::uint32_t, std::uint64_t>);
        static_assert(!CanCheckedCast<std::uint32_t, double>);
    }

    TEST(IntegerUtilTest, FromHexStringReadsTheDigitsOfEitherCase)
    {
        EXPECT_EQ(FromHexString<std::uint32_t>("70b3d5"), std::optional<std::uint32_t>{0x70B3D5U});
        EXPECT_EQ(FromHexString<std::uint32_t>("70B3D5"), std::optional<std::uint32_t>{0x70B3D5U});
        EXPECT_EQ(FromHexString<std::uint32_t>("70b3D5"), std::optional<std::uint32_t>{0x70B3D5U});
    }

    TEST(IntegerUtilTest, FromHexStringReadsEveryHexadecimalDigit)
    {
        EXPECT_EQ(FromHexString<std::uint64_t>("0123456789abcdef"),
                  std::optional<std::uint64_t>{0x0123456789ABCDEFU});
        EXPECT_EQ(FromHexString<std::uint64_t>("FEDCBA9876543210"),
                  std::optional<std::uint64_t>{0xFEDCBA9876543210U});
    }

    TEST(IntegerUtilTest, FromHexStringReadsTheDigitsAsANumberAndNotAsText)
    {
        EXPECT_EQ(FromHexString<std::uint32_t>("10"), std::optional<std::uint32_t>{16U});
        EXPECT_EQ(FromHexString<std::uint32_t>("100"), std::optional<std::uint32_t>{256U});
        EXPECT_EQ(FromHexString<std::uint32_t>("0"), std::optional<std::uint32_t>{0U});
    }

    TEST(IntegerUtilTest, FromHexStringKeepsTheLargestValueOfTheTargetType)
    {
        EXPECT_EQ(FromHexString<std::uint8_t>("ff"),
                  std::optional<std::uint8_t>{std::numeric_limits<std::uint8_t>::max()});
        EXPECT_EQ(FromHexString<std::uint16_t>("ffff"),
                  std::optional<std::uint16_t>{std::numeric_limits<std::uint16_t>::max()});
        EXPECT_EQ(FromHexString<std::uint32_t>("ffffffff"),
                  std::optional<std::uint32_t>{UINT32_HIGHEST});
        EXPECT_EQ(FromHexString<std::uint64_t>("ffffffffffffffff"),
                  std::optional<std::uint64_t>{std::numeric_limits<std::uint64_t>::max()});
    }

    TEST(IntegerUtilTest, FromHexStringRefusesANumberAboveTheTargetType)
    {
        EXPECT_FALSE(FromHexString<std::uint8_t>("100").has_value());
        EXPECT_FALSE(FromHexString<std::uint16_t>("10000").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("100000000").has_value());
        EXPECT_FALSE(FromHexString<std::uint64_t>("10000000000000000").has_value());
        EXPECT_FALSE(FromHexString<std::uint64_t>("fffffffffffffffff").has_value());
    }

    TEST(IntegerUtilTest, FromHexStringRefusesAWayTooLongNumber)
    {
        const std::string tooLong(1000, 'f');

        EXPECT_FALSE(FromHexString<std::uint8_t>(tooLong).has_value());
        EXPECT_FALSE(FromHexString<std::uint64_t>(tooLong).has_value());
    }

    TEST(IntegerUtilTest, FromHexStringKeepsALeadingZeroOutOfTheNumberOfDigitsOfTheType)
    {
        EXPECT_EQ(FromHexString<std::uint8_t>("00ff"), std::optional<std::uint8_t>{0xFFU});
        EXPECT_EQ(FromHexString<std::uint8_t>("000000000000000000000000ff"),
                  std::optional<std::uint8_t>{0xFFU});
        EXPECT_EQ(FromHexString<std::uint8_t>("0000000000"), std::optional<std::uint8_t>{0U});
        EXPECT_FALSE(FromHexString<std::uint8_t>("000000000000000000000000100").has_value());
    }

    TEST(IntegerUtilTest, FromHexStringRefusesAnEmptyString)
    {
        EXPECT_FALSE(FromHexString<std::uint32_t>("").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>(std::string_view{}).has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>(std::string{}).has_value());
    }

    TEST(IntegerUtilTest, FromHexStringRefusesACharacterWhichIsNotAHexadecimalDigit)
    {
        EXPECT_FALSE(FromHexString<std::uint32_t>("g").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("G1").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1g").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1g2").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1.5").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1_0").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1:0").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("12\xC3\xA9").has_value());
    }

    TEST(IntegerUtilTest, FromHexStringReadsTheWholeStringAndNotTheDigitsWhichComeFirst)
    {
        /* The premise: the digits at the beginning of each string are a number of their own */
        ASSERT_EQ(FromHexString<std::uint32_t>("12ab"), std::optional<std::uint32_t>{0x12ABU});

        EXPECT_FALSE(FromHexString<std::uint32_t>("12abzz").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("12ab ").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("12ab\n").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("12ab-").has_value());
    }

    TEST(IntegerUtilTest, FromHexStringRefusesAPrefixAndASign)
    {
        EXPECT_FALSE(FromHexString<std::uint32_t>("0x1f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("0X1F").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("x1f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("+1f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("-1f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("-0").has_value());
    }

    TEST(IntegerUtilTest, FromHexStringRefusesSpacesAroundTheDigits)
    {
        EXPECT_FALSE(FromHexString<std::uint32_t>(" 1f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1f ").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("1 f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>("\t1f").has_value());
        EXPECT_FALSE(FromHexString<std::uint32_t>(" ").has_value());
    }

    TEST(IntegerUtilTest, FromHexStringRefusesANulCharacterInTheString)
    {
        const std::string_view withNul{"1f\0"
                                       "00",
                                       5};

        ASSERT_EQ(withNul.size(), 5U);

        EXPECT_FALSE(FromHexString<std::uint32_t>(withNul).has_value());
    }

    TEST(IntegerUtilTest, FromHexStringOnlyReadsTheGivenView)
    {
        const std::string_view longer{"12ab34"};

        EXPECT_EQ(FromHexString<std::uint32_t>(longer.substr(0, 4)),
                  std::optional<std::uint32_t>{0x12ABU});
        EXPECT_EQ(FromHexString<std::uint32_t>(longer.substr(2, 4)),
                  std::optional<std::uint32_t>{0xAB34U});
        EXPECT_EQ(FromHexString<std::uint32_t>(longer.substr(5)),
                  std::optional<std::uint32_t>{0x4U});
        EXPECT_FALSE(FromHexString<std::uint32_t>(longer.substr(6)).has_value());
    }

    TEST(IntegerUtilTest, FromHexStringTakesAStdString)
    {
        const std::string text{"70b3d5"};

        EXPECT_EQ(FromHexString<std::uint32_t>(text), std::optional<std::uint32_t>{0x70B3D5U});
    }

    TEST(IntegerUtilTest, FromHexStringReadsEveryUnsignedIntegerType)
    {
        /* The standard types by their names, not only the fixed width aliases */
        EXPECT_EQ(FromHexString<unsigned char>("ab"), std::optional<unsigned char>{0xABU});
        EXPECT_EQ(FromHexString<unsigned short>("abcd"), std::optional<unsigned short>{0xABCDU});
        EXPECT_EQ(FromHexString<unsigned int>("abcdef"), std::optional<unsigned int>{0xABCDEFU});
        EXPECT_EQ(FromHexString<unsigned long>("abcdef"), std::optional<unsigned long>{0xABCDEFU});
        EXPECT_EQ(FromHexString<unsigned long long>("abcdef"),
                  std::optional<unsigned long long>{0xABCDEFU});
    }

    TEST(IntegerUtilTest, FromHexStringDoesNotThrow)
    {
        static_assert(noexcept(FromHexString<std::uint32_t>(std::string_view{})));

        EXPECT_NO_THROW(FromHexString<std::uint32_t>(std::string(1000, 'f')));
    }

    TEST(IntegerUtilTest, FromHexStringOnlyTakesAnUnsignedIntegerTypeAtCompileTime)
    {
        static_assert(CanFromHexString<std::uint8_t>);
        static_assert(CanFromHexString<std::uint16_t>);
        static_assert(CanFromHexString<std::uint32_t>);
        static_assert(CanFromHexString<std::uint64_t>);

        static_assert(!CanFromHexString<std::int8_t>);
        static_assert(!CanFromHexString<std::int32_t>);
        static_assert(!CanFromHexString<std::int64_t>);
        static_assert(!CanFromHexString<bool>);
        static_assert(!CanFromHexString<char>);
        static_assert(!CanFromHexString<wchar_t>);
        static_assert(!CanFromHexString<char8_t>);
        static_assert(!CanFromHexString<char16_t>);
        static_assert(!CanFromHexString<char32_t>);
        static_assert(!CanFromHexString<const std::uint32_t>);
        static_assert(!CanFromHexString<float>);
        static_assert(!CanFromHexString<double>);
    }

    TEST(IntegerUtilTest, FromDoubleKeepsAWholeNumberWhichFitsTheTargetType)
    {
        EXPECT_EQ(FromDouble<std::uint32_t>(517675.0), std::optional<std::uint32_t>{517675U});
        EXPECT_EQ(FromDouble<std::uint8_t>(42.0), std::optional<std::uint8_t>{42U});
        EXPECT_EQ(FromDouble<std::int32_t>(-517675.0), std::optional<std::int32_t>{-517675});
        EXPECT_EQ(FromDouble<std::int64_t>(-1.0), std::optional<std::int64_t>{-1});
        EXPECT_EQ(FromDouble<std::uint32_t>(1.0), std::optional<std::uint32_t>{1U});
        EXPECT_EQ(FromDouble<std::uint32_t>(0.0), std::optional<std::uint32_t>{0U});
    }

    TEST(IntegerUtilTest, FromDoubleKeepsBothLimitsOfTheTargetType)
    {
        EXPECT_EQ(FromDouble<std::uint8_t>(255.0), std::optional<std::uint8_t>{0xFFU});
        EXPECT_EQ(FromDouble<std::uint16_t>(65535.0), std::optional<std::uint16_t>{0xFFFFU});
        EXPECT_EQ(FromDouble<std::uint32_t>(4294967295.0),
                  std::optional<std::uint32_t>{UINT32_HIGHEST});
        EXPECT_EQ(FromDouble<std::int8_t>(127.0), std::optional<std::int8_t>{INT8_HIGHEST});
        EXPECT_EQ(FromDouble<std::int8_t>(-128.0), std::optional<std::int8_t>{INT8_LOWEST});
        EXPECT_EQ(FromDouble<std::int32_t>(2147483647.0),
                  std::optional<std::int32_t>{std::numeric_limits<std::int32_t>::max()});
        EXPECT_EQ(FromDouble<std::int32_t>(-2147483648.0),
                  std::optional<std::int32_t>{std::numeric_limits<std::int32_t>::lowest()});
    }

    TEST(IntegerUtilTest, FromDoubleRefusesANumberAboveTheTargetType)
    {
        EXPECT_FALSE(FromDouble<std::uint8_t>(256.0).has_value());
        EXPECT_FALSE(FromDouble<std::uint32_t>(4294967296.0).has_value());
        EXPECT_FALSE(FromDouble<std::int8_t>(128.0).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(2147483648.0).has_value());
        EXPECT_FALSE(FromDouble<std::uint32_t>(1e300).has_value());
        EXPECT_FALSE(FromDouble<std::int64_t>(std::numeric_limits<double>::max()).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleRefusesANumberBelowTheTargetType)
    {
        EXPECT_FALSE(FromDouble<std::uint8_t>(-1.0).has_value());
        EXPECT_FALSE(FromDouble<std::uint32_t>(-517675.0).has_value());
        EXPECT_FALSE(FromDouble<std::uint64_t>(-1.0).has_value());
        EXPECT_FALSE(FromDouble<std::int8_t>(-129.0).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(-2147483649.0).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(-1e300).has_value());
        EXPECT_FALSE(FromDouble<std::int64_t>(std::numeric_limits<double>::lowest()).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleRefusesANumberWithAFractionalPart)
    {
        /* The premise: a static_cast truncates the fractional part, silently */
        ASSERT_EQ(static_cast<std::uint32_t>(2.7), 2U);

        EXPECT_FALSE(FromDouble<std::uint32_t>(2.7).has_value());
        EXPECT_FALSE(FromDouble<std::uint32_t>(0.1).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(-2.7).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(-0.1).has_value());
        EXPECT_FALSE(FromDouble<std::uint8_t>(254.5).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleRefusesANumberWhichOnlyDiffersFromAWholeOneByTheLastDigit)
    {
        EXPECT_FALSE(FromDouble<std::uint32_t>(std::nextafter(3.0, 4.0)).has_value());
        EXPECT_FALSE(FromDouble<std::uint32_t>(std::nextafter(3.0, 2.0)).has_value());
        EXPECT_FALSE(FromDouble<std::uint32_t>(std::nextafter(1.0, 0.0)).has_value());
        EXPECT_FALSE(FromDouble<std::uint8_t>(std::nextafter(255.0, 256.0)).has_value());
        EXPECT_FALSE(FromDouble<std::int8_t>(std::nextafter(-128.0, -129.0)).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleRefusesANegativeFractionForAnUnsignedTargetType)
    {
        /* The premise: a static_cast turns it to zero, a valid number */
        ASSERT_EQ(static_cast<std::uint32_t>(-0.5), 0U);

        EXPECT_FALSE(FromDouble<std::uint32_t>(-0.5).has_value());
        EXPECT_FALSE(
            FromDouble<std::uint32_t>(-std::numeric_limits<double>::denorm_min()).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleTakesNegativeZeroForZero)
    {
        EXPECT_EQ(FromDouble<std::uint32_t>(-0.0), std::optional<std::uint32_t>{0U});
        EXPECT_EQ(FromDouble<std::int32_t>(-0.0), std::optional<std::int32_t>{0});
    }

    TEST(IntegerUtilTest, FromDoubleRefusesNotANumberAndInfinity)
    {
        const double notANumber{std::numeric_limits<double>::quiet_NaN()};
        const double infinity{std::numeric_limits<double>::infinity()};

        EXPECT_FALSE(FromDouble<std::uint8_t>(notANumber).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(notANumber).has_value());
        EXPECT_FALSE(FromDouble<std::uint64_t>(notANumber).has_value());
        EXPECT_FALSE(FromDouble<std::int64_t>(notANumber).has_value());
        EXPECT_FALSE(FromDouble<std::uint8_t>(infinity).has_value());
        EXPECT_FALSE(FromDouble<std::uint8_t>(-infinity).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(infinity).has_value());
        EXPECT_FALSE(FromDouble<std::int32_t>(-infinity).has_value());
        EXPECT_FALSE(FromDouble<std::uint64_t>(infinity).has_value());
        EXPECT_FALSE(FromDouble<std::int64_t>(-infinity).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleKeepsTheExactLimitsOfAnUnsigned64BitType)
    {
        /* The premise: the largest value is not a double, it becomes the double above it */
        ASSERT_EQ(static_cast<double>(std::numeric_limits<std::uint64_t>::max()), TWO_POW_64);

        const double belowLimit{std::nextafter(TWO_POW_64, 0.0)};

        EXPECT_FALSE(FromDouble<std::uint64_t>(TWO_POW_64).has_value());
        EXPECT_EQ(FromDouble<std::uint64_t>(belowLimit),
                  std::optional<std::uint64_t>{std::numeric_limits<std::uint64_t>::max() - 2047U});
        EXPECT_EQ(FromDouble<std::uint64_t>(0.0), std::optional<std::uint64_t>{0U});
        EXPECT_FALSE(FromDouble<std::uint64_t>(-1.0).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleKeepsTheExactLimitsOfASigned64BitType)
    {
        /* The premise: the largest value is not a double, it becomes the double above it */
        ASSERT_EQ(static_cast<double>(std::numeric_limits<std::int64_t>::max()), TWO_POW_63);

        const double belowLimit{std::nextafter(TWO_POW_63, 0.0)};
        const double aboveLowest{std::nextafter(-TWO_POW_63, 0.0)};
        const double belowLowest{std::nextafter(-TWO_POW_63, -TWO_POW_64)};

        EXPECT_FALSE(FromDouble<std::int64_t>(TWO_POW_63).has_value());
        EXPECT_EQ(FromDouble<std::int64_t>(belowLimit),
                  std::optional<std::int64_t>{std::numeric_limits<std::int64_t>::max() - 1023});
        EXPECT_EQ(FromDouble<std::int64_t>(-TWO_POW_63),
                  std::optional<std::int64_t>{std::numeric_limits<std::int64_t>::lowest()});
        EXPECT_EQ(FromDouble<std::int64_t>(aboveLowest),
                  std::optional<std::int64_t>{std::numeric_limits<std::int64_t>::lowest() + 1024});
        EXPECT_FALSE(FromDouble<std::int64_t>(belowLowest).has_value());
    }

    TEST(IntegerUtilTest, FromDoubleKeepsAWholeNumberBeyondTheDigitsOfADouble)
    {
        /* Every double above 2^53 is a whole number, an even one first */
        constexpr double ABOVE_TWO_POW_53{9007199254740994.0};

        EXPECT_EQ(FromDouble<std::uint64_t>(ABOVE_TWO_POW_53),
                  std::optional<std::uint64_t>{9007199254740994U});
        EXPECT_EQ(FromDouble<std::int64_t>(-ABOVE_TWO_POW_53),
                  std::optional<std::int64_t>{-9007199254740994});
    }

    TEST(IntegerUtilTest, FromDoubleConvertsToEveryIntegerType)
    {
        EXPECT_EQ(FromDouble<std::uint8_t>(100.0), std::optional<std::uint8_t>{100U});
        EXPECT_EQ(FromDouble<std::uint16_t>(100.0), std::optional<std::uint16_t>{100U});
        EXPECT_EQ(FromDouble<std::uint32_t>(100.0), std::optional<std::uint32_t>{100U});
        EXPECT_EQ(FromDouble<std::uint64_t>(100.0), std::optional<std::uint64_t>{100U});
        EXPECT_EQ(FromDouble<std::int8_t>(-100.0), std::optional<std::int8_t>{-100});
        EXPECT_EQ(FromDouble<std::int16_t>(-100.0), std::optional<std::int16_t>{-100});
        EXPECT_EQ(FromDouble<std::int32_t>(-100.0), std::optional<std::int32_t>{-100});
        EXPECT_EQ(FromDouble<std::int64_t>(-100.0), std::optional<std::int64_t>{-100});
    }

    TEST(IntegerUtilTest, FromDoubleIsUsableInAConstantExpression)
    {
        static_assert(FromDouble<std::uint32_t>(TWO_POW_32 - 1.0).has_value());
        static_assert(!FromDouble<std::uint32_t>(TWO_POW_32).has_value());
        static_assert(!FromDouble<std::uint32_t>(FRACTIONAL).has_value());
        static_assert(!FromDouble<std::uint32_t>(-1.0).has_value());
        static_assert(
            !FromDouble<std::uint32_t>(std::numeric_limits<double>::quiet_NaN()).has_value());
        static_assert(
            !FromDouble<std::int32_t>(std::numeric_limits<double>::infinity()).has_value());
        static_assert(FromDouble<std::int8_t>(static_cast<double>(INT8_LOWEST)).value() ==
                      INT8_LOWEST);
        static_assert(!FromDouble<std::uint64_t>(TWO_POW_64).has_value());
        static_assert(noexcept(FromDouble<std::uint8_t>(0.0)));

        constexpr std::optional<std::uint32_t> converted{
            FromDouble<std::uint32_t>(TWO_POW_32 - 1.0)};
        EXPECT_EQ(converted, std::optional<std::uint32_t>{UINT32_HIGHEST});
    }

    TEST(IntegerUtilTest, FromDoubleRefusesBoolAndTheCharacterTypesAtCompileTime)
    {
        /* The integer types stay accepted, 8 bits wide ones included */
        static_assert(CanFromDouble<std::uint32_t>);
        static_assert(CanFromDouble<std::int32_t>);
        static_assert(CanFromDouble<std::uint8_t>);
        static_assert(CanFromDouble<std::int8_t>);
        static_assert(CanFromDouble<std::uint64_t>);
        static_assert(CanFromDouble<std::int64_t>);

        static_assert(!CanFromDouble<bool>);
        static_assert(!CanFromDouble<char>);
        static_assert(!CanFromDouble<wchar_t>);
        static_assert(!CanFromDouble<char8_t>);
        static_assert(!CanFromDouble<char16_t>);
        static_assert(!CanFromDouble<char32_t>);
        static_assert(!CanFromDouble<const std::uint32_t>);
        static_assert(!CanFromDouble<float>);
        static_assert(!CanFromDouble<double>);
    }

} // namespace
} // namespace act::num::IntegerUtil
