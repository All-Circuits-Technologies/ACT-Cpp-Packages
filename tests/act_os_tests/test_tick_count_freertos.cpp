// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_tick_count_freertos.cpp
 * @brief Unit tests of the arithmetic of the ticks of the FreeRTOS port, with the count of 32 bits
 *        of a microcontroller, which the POSIX port of the tests does not have
 */

#include "tick_count.hpp"

#include <chrono>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

namespace act::os::ticks
{
namespace
{

    using namespace std::chrono_literals;

    /** @brief A count of 32 bits that starts 4096 ticks before its overflow */
    constexpr std::uint32_t INITIAL_32 = 0xFFFFF000;

    /** @brief The longest wait of a count of 32 bits: portMAX_DELAY - 1 */
    constexpr std::uint32_t MOST_32 = std::numeric_limits<std::uint32_t>::max() - 1;

    TEST(TickCountTest, StartsAtZero)
    {
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(0, INITIAL_32, INITIAL_32), 0);
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(0, 0, 0), 0);
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(0, INITIAL_32 + 2, INITIAL_32), 2);
    }

    TEST(TickCountTest, PassesTheOverflowOf32Bits)
    {
        constexpr std::uint32_t beforeNb = 0x1000;
        constexpr std::uint32_t last = std::numeric_limits<std::uint32_t>::max();

        EXPECT_EQ(TicksSinceStart<std::uint32_t>(0, last, INITIAL_32), beforeNb - 1);
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(1, 0, INITIAL_32), beforeNb);
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(1, 5, INITIAL_32), beforeNb + 5);
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(2, 5, 0), 0x2'0000'0005);
        // Far beyond 32 bits: the count of a device that runs for years
        EXPECT_EQ(TicksSinceStart<std::uint32_t>(1000, 0, 0), std::uint64_t{1000} << 32U);
    }

    TEST(TickCountTest, PassesTheOverflowOf64Bits)
    {
        constexpr std::uint64_t initial = ~std::uint64_t{0xFFF};

        EXPECT_EQ(TicksSinceStart<std::uint64_t>(0, initial + 4, initial), 4);
        EXPECT_EQ(TicksSinceStart<std::uint64_t>(1, 5, initial), 0x1005);
    }

    TEST(TickCountTest, DelayIsRoundedUp)
    {
        EXPECT_EQ(DelayToTicks<std::uint32_t>(1us, 1ms, MOST_32), 1);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(1ms, 1ms, MOST_32), 1);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(1001us, 1ms, MOST_32), 2);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(10ms, 1ms, MOST_32), 10);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(25ms, 10ms, MOST_32), 3);
    }

    TEST(TickCountTest, DelayIsCapped)
    {
        // portMAX_DELAY would wait for ever
        constexpr std::chrono::microseconds lastWait = std::chrono::milliseconds(MOST_32);

        EXPECT_EQ(DelayToTicks<std::uint32_t>(lastWait - 1ms, 1ms, MOST_32), MOST_32 - 1);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(lastWait, 1ms, MOST_32), MOST_32);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(lastWait + 1ms, 1ms, MOST_32), MOST_32);
        EXPECT_EQ(DelayToTicks<std::uint32_t>(std::chrono::microseconds::max(), 1ms, MOST_32),
                  MOST_32);
        EXPECT_EQ(DelayToTicks<std::uint64_t>(std::chrono::microseconds::max(), 1us, 7), 7);
    }

} // namespace
} // namespace act::os::ticks
