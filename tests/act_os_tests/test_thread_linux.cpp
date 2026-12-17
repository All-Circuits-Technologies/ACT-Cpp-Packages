// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_thread_linux.cpp
 * @brief Unit tests of what only the Linux port of Thread promises: its optional name, and its
 *        assertions in the builds that keep assert().
 */

#include "act_os/notification.hpp"
#include "act_os/thread.hpp"

#include "test_threads.hpp"

#include <array>
#include <cstddef>
#include <string>

#include <gtest/gtest.h>
#include <pthread.h>

namespace act::os
{
namespace
{

    /** @brief More than the size of a name in Linux */
    constexpr std::size_t NAME_SIZE = 32;

    /** @brief Start a thread and get the name that the OS has for it */
    std::string NameInTheOs(const ThreadConfig &config)
    {
        std::array<char, NAME_SIZE> name{};
        Thread thread;
        thread.start(config,
                     [&name]() { pthread_getname_np(pthread_self(), name.data(), name.size()); });
        thread.join();
        return name.data();
    }

    TEST(ThreadLinuxTest, GivesItsNameToTheOs)
    {
        EXPECT_EQ(NameInTheOs({.name = "motor"}), "motor");
    }

    TEST(ThreadLinuxTest, LongNameIsCut)
    {
        EXPECT_EQ(NameInTheOs({.name = "exactly15chars_"}), "exactly15chars_");
        EXPECT_EQ(NameInTheOs({.name = "exactly15chars_and_more"}), "exactly15chars_");
    }

    TEST(ThreadLinuxTest, WithoutNameKeepsThatOfItsCreator)
    {
        std::array<char, NAME_SIZE> own{};
        pthread_getname_np(pthread_self(), own.data(), own.size());

        EXPECT_EQ(NameInTheOs({}), own.data());
        EXPECT_EQ(NameInTheOs({.name = nullptr}), own.data());
    }

#ifndef NDEBUG

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH
    TEST(ThreadDeathTest, StartedTwiceAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                Thread thread;
                thread.start({}, []() {});
                thread.start({}, []() {});
            },
            "is joined before it starts again");
    }

    TEST(ThreadDeathTest, JoinedByItselfAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                Thread thread;
                thread.start({}, [&thread]() { thread.join(); });
                thread.join();
            },
            "does not join itself");
    }

    TEST(ThreadDeathTest, JoinedWithoutAStartAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                Thread thread;
                thread.join();
            },
            "is started before it is joined");
    }

    TEST(ThreadDeathTest, JoinedByTwoThreadsAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                Notification never;
                Thread thread;
                thread.start({}, [&never]() { never.wait(); });
                const TestThread other([&thread]() { thread.join(); });
                thread.join();
            },
            "one thread at a time joins a thread");
    }
    // NOLINTEND(readability-function-cognitive-complexity)

#endif

} // namespace
} // namespace act::os
