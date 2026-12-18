// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_assert.cpp
 * @brief Unit tests of ACT_OS_ASSERT on every port: a condition that holds goes on. One that does
 * not is a death test on Linux and a mistake under FreeRTOS.
 */

#include "act_os/assert.hpp"

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    TEST(AssertTest, ConditionThatHoldsGoesOn)
    {
        const bool isRight = true;

        ACT_OS_ASSERT(isRight && "a condition that holds");

        SUCCEED();
    }

} // namespace
} // namespace act::os
