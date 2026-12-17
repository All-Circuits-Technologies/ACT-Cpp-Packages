// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_min_level.cpp
 * @brief Unit tests for the minimum level of the build, with act_logger built at INFO.
 */

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/logger_stream.hpp"
#include "act_logger/text.hpp"
#include "recording_log_output.hpp"

#include <concepts>
#include <string_view>
#include <type_traits>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using foundation::LogsLevel;
    using testing::ElementsAre;
    using testing::IsEmpty;

    static_assert(MIN_LEVEL == LogsLevel::INFO);

    static_assert(
        std::same_as<decltype(&Logger::traceStream), NullLoggerStream (Logger::*)() const>);
    static_assert(
        std::same_as<decltype(&Logger::debugStream), NullLoggerStream (Logger::*)() const>);
    static_assert(std::same_as<decltype(&Logger::infoStream), LoggerStream (Logger::*)() const>);

    /** @brief A format that only a number takes */
    constexpr const char *FOR_A_NUMBER = "{:d}";

    /**
     * @brief True when debug() builds with FOR_A_NUMBER and a value of this type
     *
     * debug() takes a Format, whose check is a constant expression only when the text is right.
     */
    template <typename T>
    concept DebugBuildsForANumber = requires {
        static_cast<void (Logger::*)(const Format<T> &, const T &) const>(&Logger::debug<T>);
        typename std::bool_constant<(static_cast<void>(Format<T>{FOR_A_NUMBER}), true)>;
    };

    static_assert(DebugBuildsForANumber<int>);

    class MinLevelTest : public testing::Test
    {
      protected:
        MinLevelTest()
        {
            m_manager.addOutput(m_output);
            m_logger.setLevel(LogsLevel::TRACE);
        }

        DefaultLogLayout m_layout;
        RecordingLogOutput m_output{m_layout};
        LogManager m_manager;
        Logger m_logger{"app", m_manager};
    };

    TEST_F(MinLevelTest, DropsTheLevelsBelowTheMinimum)
    {
        m_logger.trace("a");
        m_logger.trace("{}", 1);
        m_logger.traceStream() << "a" << 1;
        m_logger.debug("a");
        m_logger.debug("{}", 1);
        m_logger.debugStream() << "a" << 1;
        EXPECT_THAT(m_output.lines(), IsEmpty());

        m_logger.info("a");
        m_logger.info("{}", 1);
        m_logger.infoStream() << "a" << 1;
        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app] a", "[INFO] [app] 1", "[INFO] [app] a1"));
    }

    TEST_F(MinLevelTest, TellsThatADroppedLevelIsNotLogged)
    {
        EXPECT_FALSE(m_logger.wouldBeLogged(LogsLevel::TRACE));
        EXPECT_FALSE(m_logger.wouldBeLogged(LogsLevel::DEBG));
        EXPECT_TRUE(m_logger.wouldBeLogged(LogsLevel::INFO));
    }

    TEST_F(MinLevelTest, DropsTheLevelsKnownAtRunTime)
    {
        m_logger.log(LogsLevel::DEBG, "a");
        m_logger.log(LogsLevel::DEBG, "{}", 1);
        m_logger.logStream(LogsLevel::DEBG) << "a" << 1;

        EXPECT_THAT(m_output.lines(), IsEmpty());

        m_logger.log(LogsLevel::INFO, "a");
        m_logger.log(LogsLevel::INFO, "{}", 1);
        m_logger.logStream(LogsLevel::INFO) << "a" << 1;
        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app] a", "[INFO] [app] 1", "[INFO] [app] a1"));
    }

    TEST_F(MinLevelTest, EvaluatesTheArgumentsOfADroppedLine)
    {
        int count = 0;

        m_logger.debug("{}", ++count);
        m_logger.debugStream() << ++count;

        EXPECT_EQ(count, 2);
        EXPECT_THAT(m_output.lines(), IsEmpty());
    }

    TEST_F(MinLevelTest, ChecksADroppedFormat)
    {
        EXPECT_TRUE(DebugBuildsForANumber<int>);
        EXPECT_FALSE(DebugBuildsForANumber<std::string_view>);
    }

} // namespace
} // namespace act::logger
