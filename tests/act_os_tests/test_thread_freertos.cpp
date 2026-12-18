// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_thread_freertos.cpp
 * @brief Unit tests of what only the FreeRTOS port of Thread promises: start before the scheduler,
 *        its config, and a task that the kernel has forgotten once it is joined.
 */

#include "act_os/thread.hpp"

#include "early_mutexes.hpp"
#include "test_threads.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <atomic>
#include <concepts>
#include <cstddef>
#include <string>

#include <gtest/gtest.h>

namespace act::os
{
namespace
{

    constexpr UBaseType_t OWN_PRIORITY = 2;
    constexpr UBaseType_t URGENT_PRIORITY = 4;
    constexpr std::size_t STACK_SIZE = 1024;

    template <typename TConfig>
    concept BuiltFromItsNameOnly = requires { TConfig{.name = "name"}; };

    template <typename TConfig>
    concept BuiltWithoutPriority =
        requires(ThreadStack<STACK_SIZE> &stack) { TConfig{.name = "name", .stack = stack}; };

    template <typename TConfig>
    concept BuiltWithoutStack = requires { TConfig{.name = "name", .priority = 1}; };

    template <typename TConfig>
    concept BuiltWithBoth =
        requires(ThreadStack<STACK_SIZE> &stack) { TConfig{.priority = 1, .stack = stack}; };

    TEST(ThreadFreertosTest, ConfigNeedsPriorityAndStack)
    {
        static_assert(!std::default_initializable<ThreadConfig>);
        static_assert(!BuiltFromItsNameOnly<ThreadConfig>);
        static_assert(!BuiltWithoutPriority<ThreadConfig>);
        static_assert(!BuiltWithoutStack<ThreadConfig>);
        static_assert(BuiltWithBoth<ThreadConfig>);
    }

    TEST(ThreadFreertosTest, StackHasTheBytesAskedFor)
    {
        static_assert(sizeof(ThreadStack<STACK_SIZE>) == STACK_SIZE);
        static_assert(sizeof(ThreadStack<STACK_SIZE - 1>) == STACK_SIZE);
    }

    TEST(ThreadFreertosTest, StartedBeforeTheScheduler)
    {
        ASSERT_TRUE(EARLY_THREAD.isStarted());
        EARLY_THREAD.join();

        EXPECT_TRUE(IS_EARLY_THREAD_RUN);
    }

    TEST(ThreadFreertosTest, HasItsPriorityAndItsName)
    {
        struct State
        {
            UBaseType_t priority = 0;
            std::string name = std::string(configMAX_TASK_NAME_LEN, ' ');
            std::atomic<bool> isRun = false;
        } state;
        ThreadConfig config = TestConfig();
        config.name = "urgent";
        config.priority = URGENT_PRIORITY;
        ASSERT_EQ(uxTaskPriorityGet(nullptr), OWN_PRIORITY);

        Thread thread;
        thread.start(config, [&state]() {
            state.priority = uxTaskPriorityGet(nullptr);
            state.name = pcTaskGetName(nullptr);
            state.isRun = true;
        });
        EXPECT_TRUE(state.isRun);
        thread.join();

        EXPECT_EQ(state.priority, URGENT_PRIORITY);
        EXPECT_EQ(state.name, "urgent");
    }

    TEST(ThreadFreertosTest, NullNameIsEmpty)
    {
        char first = 'a';
        ThreadConfig config = TestConfig();
        config.name = nullptr;

        Thread thread;
        thread.start(config, [&first]() { first = *pcTaskGetName(nullptr); });
        thread.join();

        EXPECT_EQ(first, '\0');
    }

    TEST(ThreadFreertosTest, KernelForgetsTheTaskOnceJoined)
    {
        const UBaseType_t before = uxTaskGetNumberOfTasks();
        Thread thread;

        thread.start(TestConfig(), []() {});
        EXPECT_EQ(uxTaskGetNumberOfTasks(), before + 1);
        thread.join();

        EXPECT_EQ(uxTaskGetNumberOfTasks(), before);
    }

} // namespace
} // namespace act::os
