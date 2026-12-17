// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_stream_assert.cpp
 * @brief The mistake a stream detects, in the builds that keep assert().
 */

#ifndef NDEBUG

#include "act_stream/stream.hpp"
#include "act_stream/stream_subscription.hpp"

#include <optional>
#include <utility>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    /** @brief A stream a callback destroys */
    struct Doomed
    {
        /** @brief The stream */
        std::optional<Stream<int>> stream{std::in_place};

        /** @brief Its one subscription */
        std::optional<StreamSubscription<int>> subscription;
    };

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH
    // NOLINTBEGIN(bugprone-unchecked-optional-access): the stream is there until its callback
    TEST(StreamDeathTest, StreamDestroyedFromItsOwnCallbackAsserts)
    {
        EXPECT_DEATH(
            {
                Doomed doomed;
                doomed.subscription =
                    doomed.stream->subscribe([&doomed](const int &) { doomed.stream.reset(); });
                doomed.stream->emit(1);
            },
            "a stream is not destroyed from its own callback");
    }
    // NOLINTEND(bugprone-unchecked-optional-access)
    // NOLINTEND(readability-function-cognitive-complexity)

} // namespace
} // namespace act::stream

#endif
