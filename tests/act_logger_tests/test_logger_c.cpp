// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_logger_c.cpp
 * @brief Unit tests for the lines of a component in C, with each engine and each minimum level.
 */

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.h"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"
#include "c_calls.h"
#include "recording_log_output.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using foundation::LogsLevel;
    using testing::ElementsAre;
    using testing::IsEmpty;

    template <typename T>
    concept HasHandle = requires(T &&logger) { toHandle(std::forward<T>(logger)); };

    static_assert(HasHandle<Logger &> && HasHandle<const Logger &>);
    // The handle would outlive the logger
    static_assert(!HasHandle<Logger> && !HasHandle<const Logger>);

    /** @brief The lowest level kept in the binary, as an integer to compare it with those of C */
    constexpr int KEPT_FROM = MIN_LEVEL;

    /** @brief The start of a line for each level, the lowest first */
    constexpr std::array STARTS{"[TRACE] [app/c] ",
                                "[DEBUG] [app/c] ",
                                "[INFO] [app/c] ",
                                "[WARN] [app/c] ",
                                "[ERROR] [app/c] ",
                                "[FATAL] [app/c] "};

    class LoggerCTest : public testing::Test
    {
      protected:
        LoggerCTest()
        {
            m_manager.addOutput(m_output);
            c_calls_init(toHandle(m_logger));
        }

        /** @brief Write the lines of every level, and get those expected from a level */
        static std::vector<std::string> WriteEveryLevel(LogsLevel::Enum from)
        {
            constexpr std::int32_t negative = -123456;
            constexpr std::uint32_t large = 4000000000;
            constexpr std::uint32_t padded = 0xABCDEF;
            c_calls_every_level(negative, large, "name", padded);

            std::vector<std::string> expected;
            for (int level = LogsLevel::TRACE; level < LogsLevel::NONE; ++level)
            {
                if (level >= from && level >= KEPT_FROM)
                {
                    expected.push_back(STARTS.at(static_cast<std::size_t>(level)) +
                                       std::string("-123456 4000000000 name 0x00abcdef"));
                }
            }
            return expected;
        }

        DefaultLogLayout m_layout;
        RecordingLogOutput m_output{m_layout};
        LogManager m_manager;
        Logger m_parent{"app", m_manager};
        Logger m_logger{"c", m_parent};
    };

    TEST_F(LoggerCTest, WritesEachLevelWithItsPath)
    {
        m_logger.setLevel(LogsLevel::TRACE);

        const std::vector<std::string> expected = WriteEveryLevel(LogsLevel::TRACE);

        EXPECT_EQ(m_output.lines(), expected);
    }

    TEST_F(LoggerCTest, FollowsTheLevelOfItsLogger)
    {
        std::vector<std::string> expected = WriteEveryLevel(LogsLevel::INFO);
        EXPECT_EQ(m_output.lines(), expected);

        m_parent.setLevel(LogsLevel::WARNING);
        std::ranges::copy(WriteEveryLevel(LogsLevel::WARNING), std::back_inserter(expected));
        EXPECT_EQ(m_output.lines(), expected);

        EXPECT_TRUE(m_manager.setLevel("app/c", LogsLevel::ERR));
        std::ranges::copy(WriteEveryLevel(LogsLevel::ERR), std::back_inserter(expected));
        EXPECT_EQ(m_output.lines(), expected);
    }

    TEST_F(LoggerCTest, SharesItsLoggerWithCpp)
    {
        m_logger.info("from {}", "C++");
        c_calls_info_text("from C");

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app/c] from C++", "[INFO] [app/c] from C"));
    }

    TEST_F(LoggerCTest, TreatsBracesAsText)
    {
        c_calls_info_braces();

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app/c] {} {:d} 100%"));
    }

    TEST_F(LoggerCTest, CutsALongMessage)
    {
        constexpr std::size_t FAR = 1000;
        const std::string cut(MESSAGE_LENGTH - 3, 'x');

        c_calls_info_text(std::string(MESSAGE_LENGTH, 'x').c_str());
        c_calls_info_text(std::string(MESSAGE_LENGTH + 1, 'x').c_str());
        c_calls_info_text(std::string(FAR, 'x').c_str());

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app/c] " + cut + "xxx",
                                "[INFO] [app/c] " + cut + "...",
                                "[INFO] [app/c] " + cut + "..."));
    }

    TEST_F(LoggerCTest, WritesAnEmptyMessage)
    {
        c_calls_info_text("");
        c_calls_info_refused();

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app/c] ", "[INFO] [app/c] "));
    }

    TEST_F(LoggerCTest, FollowsALevelKnownAtRunTime)
    {
        c_calls_log(LOGGER_LEVEL_DEBUG, "off");
        c_calls_log(LOGGER_LEVEL_NONE, "never");
        EXPECT_THAT(m_output.lines(), IsEmpty());

        m_logger.setLevel(LogsLevel::TRACE);
        c_calls_log(LOGGER_LEVEL_NONE, "never");
        c_calls_log(LOGGER_LEVEL_WARNING, "on");
        EXPECT_THAT(m_output.lines(), ElementsAre("[WARN] [app/c] on"));
    }

    TEST_F(LoggerCTest, FormatsNothingWhenOff)
    {
        int evaluations = 0;

        m_logger.setLevel(LogsLevel::WARNING);
        EXPECT_EQ(c_calls_info_count(&evaluations), -1);
        // As a function call does
        EXPECT_EQ(evaluations, 1);
        EXPECT_THAT(m_output.lines(), IsEmpty());

        m_logger.setLevel(LogsLevel::INFO);
        EXPECT_EQ(c_calls_info_count(&evaluations), 1);
        EXPECT_EQ(evaluations, 2);
        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app/c] 2"));
    }

    TEST_F(LoggerCTest, DoesNotEvaluateBelowTheMinimum)
    {
        constexpr bool IS_KEPT = MIN_LEVEL <= LogsLevel::DEBG;
        int evaluations = 0;

        m_logger.setLevel(LogsLevel::TRACE);
        const int formatted = c_calls_debug_count(&evaluations);

        EXPECT_EQ(formatted, IS_KEPT ? 1 : -1);
        EXPECT_EQ(evaluations, IS_KEPT ? 1 : 0);
        EXPECT_EQ(m_output.lines().size(), IS_KEPT ? 1U : 0U);
    }

} // namespace
} // namespace act::logger
