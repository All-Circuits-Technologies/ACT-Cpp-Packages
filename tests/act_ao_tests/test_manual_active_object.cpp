// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_manual_active_object.cpp
 * @brief Unit tests of ManualActiveObject: the test runs its handler, one message at a time.
 */

#include "act_ao/abs_active_object.hpp"
#include "act_ao/abs_active_object_handler.hpp"
#include "act_ao/manual_active_object.hpp"

#include "recorder.hpp"

#include <vector>

#include <gtest/gtest.h>

namespace act::ao
{
namespace
{

    TEST(ManualActiveObjectTest, CallsOnStartOnceBeforeTheMessages)
    {
        ManualActiveObject<int> object(4);
        Recorder recorder;
        EXPECT_TRUE(object.postEvent(1));
        object.start(recorder);
        EXPECT_TRUE(recorder.log().empty());

        EXPECT_TRUE(object.runOne());
        EXPECT_FALSE(object.runOne());

        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1}));
    }

    TEST(ManualActiveObjectTest, EachStartCallsOnStart)
    {
        ManualActiveObject<int> object(4);
        Recorder first;
        Recorder second;

        object.start(first);
        EXPECT_TRUE(object.postEvent(1));
        object.runUntilIdle();
        object.start(second);
        EXPECT_TRUE(object.postEvent(2));
        object.runUntilIdle();
        object.start(second);
        object.runUntilIdle();

        EXPECT_EQ(first.log(), (std::vector{ON_START, 1}));
        EXPECT_EQ(second.log(), (std::vector{ON_START, 2, ON_START}));
    }

    TEST(ManualActiveObjectTest, HandlesOneMessageAtATime)
    {
        ManualActiveObject<int> object(4);
        Recorder recorder;
        object.start(recorder);
        EXPECT_TRUE(object.postEvent(1));
        EXPECT_TRUE(object.postEvent(2));
        EXPECT_TRUE(object.postEvent(3));

        EXPECT_TRUE(object.runOne());
        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1}));
        EXPECT_EQ(object.pending(), 2);

        object.runUntilIdle();
        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1, 2, 3}));
        EXPECT_EQ(object.pending(), 0);
    }

    TEST(ManualActiveObjectTest, RefusesWhenFull)
    {
        ManualActiveObject<int> object(2);
        Recorder recorder;
        object.start(recorder);

        EXPECT_TRUE(object.postEvent(1));
        EXPECT_TRUE(object.postEvent(2));
        EXPECT_FALSE(object.postEvent(3));
        EXPECT_EQ(object.refusedCount(), 1);

        object.runUntilIdle();
        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1, 2}));
        EXPECT_TRUE(object.postEvent(4));
    }

    TEST(ManualActiveObjectTest, HandlerCanPost)
    {
        // Its message keeps its place until it returns, so the second post of the two is refused
        struct Handler final : AbsActiveObjectHandler<int>
        {
            explicit Handler(AbsActiveObject<int> &target)
                : object(target)
            {
            }

            void handle(const int &msg) override
            {
                handled.push_back(msg);
                if (msg == 1)
                {
                    isFirstAccepted = object.postEvent(2);
                    isSecondAccepted = object.postEvent(3);
                    handled.push_back(msg);
                }
            }

            AbsActiveObject<int> &object;
            std::vector<int> handled;
            bool isFirstAccepted = false;
            bool isSecondAccepted = true;
        };
        ManualActiveObject<int> object(2);
        Handler handler(object);
        object.start(handler);

        EXPECT_TRUE(object.postEvent(1));
        object.runUntilIdle();

        EXPECT_TRUE(handler.isFirstAccepted);
        EXPECT_FALSE(handler.isSecondAccepted);
        EXPECT_EQ(handler.handled, (std::vector{1, 1, 2}));
    }

} // namespace
} // namespace act::ao
