// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_pointer_callback.cpp
 * @brief Unit tests of PointerCallback: its arguments, its empty state, and what it refuses to
 * hold.
 */

#include "act_foundation/pointer_callback.hpp"

#include <functional>
#include <string>

#include <gtest/gtest.h>

namespace act::foundation
{
namespace
{

    /** @brief The value the free function received last */
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): a function has no capture
    int RECEIVED = 0;

    /** @brief A free function that a callback holds */
    void FreeFunction(int value)
    {
        RECEIVED = value;
    }

    TEST(PointerCallbackTest, CallsWithoutArgument)
    {
        int callsNb = 0;

        const auto callback = PointerCallback<>::Of([&callsNb]() { ++callsNb; });
        callback();
        callback();

        EXPECT_EQ(callsNb, 2);
    }

    TEST(PointerCallbackTest, PassesOneArgumentByReference)
    {
        const std::string text = "text";
        const std::string *received = nullptr;

        const auto callback = PointerCallback<const std::string &>::Of(
            [&received](const std::string &value) { received = &value; });
        callback(text);

        EXPECT_EQ(received, &text);
    }

    TEST(PointerCallbackTest, PassesTwoArguments)
    {
        int sum = 0;

        const auto callback =
            PointerCallback<int, int>::Of([&sum](int left, int right) { sum = left - right; });
        callback(3, 1);

        EXPECT_EQ(sum, 2);
    }

    TEST(PointerCallbackTest, HoldsAFunction)
    {
        RECEIVED = 0;

        const auto callback = PointerCallback<int>::Of(&FreeFunction);
        callback(4);

        EXPECT_EQ(RECEIVED, 4);
    }

    TEST(PointerCallbackTest, EmptyIsFalse)
    {
        constexpr PointerCallback<int> EMPTY;
        const auto full = PointerCallback<int>::Of(&FreeFunction);
        const PointerCallback<int> copy =
            full; // NOLINT(performance-unnecessary-copy-initialization)

        EXPECT_FALSE(EMPTY);
        EXPECT_TRUE(full);
        EXPECT_TRUE(copy);
    }

    TEST(PointerCallbackTest, RefusesWhatIsNotOnePointer)
    {
        int x = 0;
        int y = 0;
        [[maybe_unused]] const auto onePointer = [&x](int value) { x = value; };
        [[maybe_unused]] const auto twoPointers = [&x, &y](int value) { x = y = value; };
        [[maybe_unused]] const auto mutableOne = [x](int value) mutable { x = value; };

        static_assert(OnePointerCallable<decltype(onePointer), int>);
        static_assert(!OnePointerCallable<decltype(onePointer)>);
        static_assert(!OnePointerCallable<decltype(onePointer), int, int>);
        static_assert(!OnePointerCallable<decltype(twoPointers), int>);
        static_assert(!OnePointerCallable<decltype(mutableOne), int>);
        static_assert(!OnePointerCallable<std::function<void(int)>, int>);
    }

} // namespace
} // namespace act::foundation
