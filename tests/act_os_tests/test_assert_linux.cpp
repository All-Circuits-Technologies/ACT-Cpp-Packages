// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_assert_linux.cpp
 * @brief Unit tests of ACT_OS_ASSERT on Linux: assert(), in the builds that keep it
 */

#include "act_os/assert.hpp"

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

#ifndef NDEBUG

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only from EXPECT_DEATH
    TEST(AssertDeathTest, ConditionThatFailsStopsWithItsText)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        const bool isWrong = false;

        EXPECT_DEATH(ACT_OS_ASSERT(isWrong && "an assertion of the port"),
                     "an assertion of the port");
    }

#endif

} // namespace
} // namespace act::os
