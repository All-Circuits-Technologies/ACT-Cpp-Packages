// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_state_stream_text.cpp
 * @brief A state stream of a value whose copy allocates, between threads. Only for Linux: a
 *        TestThread may not allocate under FreeRTOS.
 */

#include "act_stream/state_stream.hpp"

#include "test_threads.hpp"

#include <atomic>
#include <string>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    TEST(StateStreamThreadsTest, ValueIsNeverAMixOfTwo)
    {
        constexpr int emitsNb = 10000;
        constexpr int length = 100;
        const std::string allA(length, 'a');
        const std::string allB(length, 'b');
        StateStream<std::string> stream{allA};
        std::atomic<bool> isEmitting = true;
        int mixesNb = 0;

        {
            const os::TestThread emitter([&] {
                for (int count = 0; count < emitsNb; ++count)
                {
                    stream.emit((count % 2) == 0 ? allB : allA);
                }
                isEmitting = false;
            });
            while (isEmitting)
            {
                const std::string value = stream.value();
                if (value != allA && value != allB)
                {
                    ++mixesNb;
                }
            }
        }

        EXPECT_EQ(mixesNb, 0);
    }

} // namespace
} // namespace act::stream
