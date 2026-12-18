// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_stream_callback.cpp
 * @brief What a stream callback may hold: one pointer at most, trivially copyable, not mutable.
 */

#include "act_stream/stream.hpp"
#include "act_stream/stream_callback.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    /** @brief The value the free function received last */
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): a function has no capture
    int RECEIVED = 0;

    /**
     * @brief A free function subscribed by its name
     * @param value The value received
     */
    void FreeFunction(const int &value)
    {
        RECEIVED = value;
    }

    /** @brief A class whose callbacks capture this */
    struct Probe
    {
        /**
         * @brief A member function, which a stream cannot hold
         * @param value The value received
         */
        void onValue(const int &value)
        {
            received = value;
        }

        /**
         * @brief The type of a lambda that captures this
         * @return The lambda
         */
        auto capturingThis()
        {
            return [this](const int &value) { received = value; };
        }

        /** @brief The value received last */
        int received = 0;
    };

    TEST(StreamCallbackTest, AcceptsWhatHoldsOnePointer)
    {
        Probe probe;
        int x = 0;
        int *p = &x;
        const int n = x + 3;
        [[maybe_unused]] const auto byThis = probe.capturingThis();
        [[maybe_unused]] const auto none = [](const int &) {};
        [[maybe_unused]] const auto byPointer = [p](const int &value) { *p = value; };
        [[maybe_unused]] const auto byReference = [&x](const int &value) { x = value; };
        [[maybe_unused]] const auto byInt = [n](const int &value) { (void)(value + n); };

        static_assert(StreamCallback<decltype(byThis), int>);
        static_assert(StreamCallback<decltype(none), int>);
        static_assert(StreamCallback<decltype(byPointer), int>);
        static_assert(StreamCallback<decltype(byReference), int>);
        static_assert(StreamCallback<decltype(byInt), int>);
        static_assert(StreamCallback<void (*)(const int &), int>);
        static_assert(StreamCallback<std::decay_t<decltype(FreeFunction)>, int>);
    }

    TEST(StreamCallbackTest, RefusesTheRest)
    {
        int x = 0;
        int y = 0;
        const std::string text = "text";
        [[maybe_unused]] const auto mutableOne = [x](const int &value) mutable { x = value; };
        [[maybe_unused]] const auto twoPointers = [&x, &y](const int &value) { x = y = value; };
        [[maybe_unused]] const auto byString = [text](const int &value) {
            (void)(text.size() + value);
        };
        [[maybe_unused]] const auto byNonConst = [](int &value) { value = 0; };

        static_assert(!StreamCallback<std::function<void(const int &)>, int>);
        static_assert(!StreamCallback<void (Probe::*)(const int &), int>);
        static_assert(!StreamCallback<decltype(mutableOne), int>);
        static_assert(!StreamCallback<decltype(twoPointers), int>);
        static_assert(!StreamCallback<decltype(byString), int>);
        static_assert(!StreamCallback<decltype(byNonConst), int>);
    }

    TEST(StreamCallbackTest, EightBytesDependOnThePointerWidth)
    {
        const int a = RECEIVED;
        const int b = a + 1;
        const std::uint64_t wide = 1;
        const double real = 1.0;
        [[maybe_unused]] const auto twoInts = [a, b](const int &value) { (void)(a + b + value); };
        [[maybe_unused]] const auto byUint64 = [wide](const int &) { (void)wide; };
        [[maybe_unused]] const auto byDouble = [real](const int &) { (void)real; };
        constexpr bool EIGHT_BYTE_POINTER = sizeof(void *) == 8;

        static_assert(StreamCallback<decltype(twoInts), int> == EIGHT_BYTE_POINTER);
        static_assert(StreamCallback<decltype(byUint64), int> == EIGHT_BYTE_POINTER);
        static_assert(StreamCallback<decltype(byDouble), int> == EIGHT_BYTE_POINTER);
    }

    TEST(StreamCallbackTest, AFunctionNameSubscribes)
    {
        Stream<int> stream;
        RECEIVED = 0;
        const auto subscription = stream.subscribe(FreeFunction);

        stream.emit(4);

        EXPECT_EQ(RECEIVED, 4);
    }

} // namespace
} // namespace act::stream
