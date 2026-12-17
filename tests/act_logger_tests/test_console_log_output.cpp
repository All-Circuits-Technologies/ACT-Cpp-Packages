// SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_console_log_output.cpp
 * @brief Unit tests for ConsoleLogOutput: which of stdout and stderr a line goes to, and when it
 *        gets there.
 */

#include "act_logger/console_log_output.hpp"

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"

#include <cstdlib>
#include <iomanip>
#include <ios>
#include <iostream>
#include <string>

#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using foundation::LogsLevel;

    /** @brief Captures both console streams, from the start of the test to stopCapture() */
    class ConsoleLogOutputTest : public testing::Test
    {
      protected:
        void SetUp() override
        {
            testing::internal::CaptureStdout();
            testing::internal::CaptureStderr();
        }

        void TearDown() override
        {
            if (!m_captured)
            {
                stopCapture();
            }
        }

        /** @brief Stop capturing and keep what each stream received */
        void stopCapture()
        {
            m_stdout = testing::internal::GetCapturedStdout();
            m_stderr = testing::internal::GetCapturedStderr();
            m_captured = true;
        }

        /** @brief Get what stdout received, once the capture is stopped */
        [[nodiscard]] const std::string &getStdout() const
        {
            return m_stdout;
        }

        /** @brief Get what stderr received, once the capture is stopped */
        [[nodiscard]] const std::string &getStderr() const
        {
            return m_stderr;
        }

        DefaultLogLayout m_layout;

      private:
        std::string m_stdout;
        std::string m_stderr;
        bool m_captured{false};
    };

    TEST_F(ConsoleLogOutputTest, WritesToStdout)
    {
        ConsoleLogOutput output(m_layout);
        LogManager manager;
        manager.addOutput(output);

        Logger("app", manager).warning("text");
        stopCapture();

        EXPECT_EQ(getStdout(), "[WARN] [app] text\n");
        EXPECT_EQ(getStderr(), "");
    }

    TEST_F(ConsoleLogOutputTest, WritesErrorsToStderr)
    {
        ConsoleLogOutput output(m_layout);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);

        root.error("a");
        root.fatal("b");
        stopCapture();

        EXPECT_EQ(getStdout(), "");
        EXPECT_EQ(getStderr(), "[ERROR] [app] a\n[FATAL] [app] b\n");
    }

    TEST_F(ConsoleLogOutputTest, MovesTheLimitOfStderr)
    {
        ConsoleLogOutput output(m_layout, LogsLevel::TRACE, LogsLevel::NONE);
        LogManager manager;
        manager.addOutput(output);

        Logger("app", manager).fatal("text");
        stopCapture();

        EXPECT_EQ(getStdout(), "[FATAL] [app] text\n");
        EXPECT_EQ(getStderr(), "");
    }

    TEST_F(ConsoleLogOutputTest, AppliesItsMinimumLevel)
    {
        ConsoleLogOutput output(m_layout, LogsLevel::WARNING);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);

        root.info("a");
        root.warning("b");
        stopCapture();

        EXPECT_EQ(getStdout(), "[WARN] [app] b\n");
    }

    TEST_F(ConsoleLogOutputTest, IgnoresTheWidthLeftInTheStream)
    {
        constexpr int width = 10;
        ConsoleLogOutput output(m_layout);

        std::cout << std::setw(width);
        output.write(LogsLevel::INFO, "text");
        std::cout << std::setw(0);
        stopCapture();

        EXPECT_EQ(getStdout(), "text\n");
    }

    TEST_F(ConsoleLogOutputTest, WritesAfterAFailureOfTheStream)
    {
        ConsoleLogOutput output(m_layout);

        std::cout.setstate(std::ios_base::failbit);
        std::cerr.setstate(std::ios_base::badbit);
        output.write(LogsLevel::INFO, "a");
        output.write(LogsLevel::ERR, "b");
        std::cout.clear();
        std::cerr.clear();
        stopCapture();

        EXPECT_EQ(getStdout(), "a\n");
        EXPECT_EQ(getStderr(), "b\n");
    }

    // Without the fixture: EXPECT_EXIT captures stderr itself
    TEST(ConsoleLogOutputFlushTest, FlushesEachLine)
    {
        const DefaultLogLayout layout;
        ConsoleLogOutput output(layout);
        testing::internal::CaptureStdout();

        // The child writes in the same captured file, and _Exit() flushes nothing
        EXPECT_EXIT(
            {
                output.write(LogsLevel::INFO, "text");
                std::_Exit(0);
            },
            testing::ExitedWithCode(0),
            "");

        EXPECT_EQ(testing::internal::GetCapturedStdout(), "text\n");
    }

} // namespace
} // namespace act::logger
