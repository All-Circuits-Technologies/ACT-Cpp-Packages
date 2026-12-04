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
 */

#include "act_num/integer_util.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>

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

} // namespace
} // namespace act::num::IntegerUtil
