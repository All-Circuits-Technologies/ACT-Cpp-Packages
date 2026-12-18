// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_critical_section_linux.cpp
 * @brief The mistakes the Linux port of CriticalSection detects, in the builds that keep assert()
 */

#include "act_os/critical_section.hpp"

#include "test_threads.hpp"

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

#ifndef NDEBUG

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH

    TEST(CriticalSectionDeathTest, TakenTwiceBySameThreadAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                CriticalSection section;
                section.lock();
                section.lock();
            },
            "not taken twice");
    }

    TEST(CriticalSectionDeathTest, GivenBackWithoutHoldingAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                CriticalSection section;
                section.unlock();
            },
            "the thread that holds it");
    }

    TEST(CriticalSectionDeathTest, GivenBackByAnotherThreadAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");

        EXPECT_DEATH(
            {
                CriticalSection section;
                RunInThreads(1, [&section]() { section.lock(); });
                section.unlock();
            },
            "the thread that holds it");
    }

    // NOLINTEND(readability-function-cognitive-complexity)

#endif

} // namespace
} // namespace act::os
