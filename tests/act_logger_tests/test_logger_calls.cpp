// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_logger_calls.cpp
 * @brief Unit tests for the lines written with a format or with a stream, when their level is on
 *        and when it is off.
 */

#include <act_foundation/logger/logs_level.hpp>
#include <act_foundation/text/string.hpp>

#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"
#include "recording_log_output.hpp"

#include <cstdint>
#include <string>
#include <string_view>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using foundation::LogsLevel;
    using testing::ElementsAre;
    using testing::IsEmpty;

    /** @brief A text that counts how many times it is read */
    class CountingText
    {
      public:
        explicit CountingText(int &count)
            : m_count(count)
        {
        }

        // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions)
        operator std::string_view() const
        {
            ++m_count;
            return "text";
        }

      private:
        int &m_count;
    };

    class LoggerCallsTest : public testing::Test
    {
      protected:
        LoggerCallsTest()
        {
            m_manager.addOutput(m_output);
        }

        DefaultLogLayout m_layout;
        RecordingLogOutput m_output{m_layout};
        LogManager m_manager;
        Logger m_logger{"app", m_manager};
    };

    TEST_F(LoggerCallsTest, FormatsItsArguments)
    {
        constexpr double real = 1.5;
        constexpr int byte = 255;

        m_logger.info("v {} {}", 3, "x");
        m_logger.info("{} {:.2f} {:#x}", true, real, byte);

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app] v 3 x", "[INFO] [app] true 1.50 0xff"));
    }

    TEST_F(LoggerCallsTest, TreatsBracesAloneAsText)
    {
        m_logger.info("{\"a\":1}");
        m_logger.info("{}");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] {\"a\":1}", "[INFO] [app] {}"));
    }

    TEST_F(LoggerCallsTest, TakesEveryTypeOfText)
    {
        constexpr const char *chars = "chars";
        constexpr std::string_view view = "view";

        m_logger.info("literal");
        m_logger.info(chars);
        m_logger.info(view);
        m_logger.info(std::string("string"));
        m_logger.info(act::string<NAME_LENGTH>("short"));
        m_logger.info({chars, 2});

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app] literal",
                                "[INFO] [app] chars",
                                "[INFO] [app] view",
                                "[INFO] [app] string",
                                "[INFO] [app] short",
                                "[INFO] [app] ch"));
    }

    TEST_F(LoggerCallsTest, WritesANullPointerAsText)
    {
        const char *null = nullptr;

        m_logger.info(null);
        m_logger.log(LogsLevel::INFO, null);
        m_logger.info("{}", null);
        m_logger.infoStream() << null;
        m_logger.debug(null);
        m_logger.log(LogsLevel::DEBG, null);

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app] (null)",
                                "[INFO] [app] (null)",
                                "[INFO] [app] (null)",
                                "[INFO] [app] (null)"));
    }

    TEST_F(LoggerCallsTest, GivesItsLevelToEachFormat)
    {
        m_logger.setLevel(LogsLevel::TRACE);

        m_logger.trace("{}", 1);
        m_logger.debug("{}", 2);
        m_logger.info("{}", 3);
        m_logger.warning("{}", 4);
        m_logger.error("{}", 1);
        m_logger.fatal("{}", 2);
        m_logger.log(LogsLevel::WARNING, "{}", 3);

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[TRACE] [app] 1",
                                "[DEBUG] [app] 2",
                                "[INFO] [app] 3",
                                "[WARN] [app] 4",
                                "[ERROR] [app] 1",
                                "[FATAL] [app] 2",
                                "[WARN] [app] 3"));
    }

    TEST_F(LoggerCallsTest, GivesItsLevelToEachStream)
    {
        m_logger.setLevel(LogsLevel::TRACE);

        m_logger.traceStream() << 1;
        m_logger.debugStream() << 2;
        m_logger.infoStream() << 3;
        m_logger.warningStream() << 4;
        m_logger.errorStream() << 1;
        m_logger.fatalStream() << 2;
        m_logger.logStream(LogsLevel::WARNING) << 3;

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[TRACE] [app] 1",
                                "[DEBUG] [app] 2",
                                "[INFO] [app] 3",
                                "[WARN] [app] 4",
                                "[ERROR] [app] 1",
                                "[FATAL] [app] 2",
                                "[WARN] [app] 3"));
    }

    TEST_F(LoggerCallsTest, WritesAStreamAtTheEnd)
    {
        constexpr std::uint8_t letter = 65;

        m_logger.infoStream() << "v " << 3 << ' ' << true << ' ' << letter;
        m_logger.infoStream() << "next";
        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] v 3 true 65", "[INFO] [app] next"));

        {
            auto stream = m_logger.infoStream();
            stream << "a";
            stream << "b";
            EXPECT_EQ(m_output.lines().size(), 2U);
        }
        ASSERT_EQ(m_output.lines().size(), 3U);
        EXPECT_EQ(m_output.lines().back(), "[INFO] [app] ab");
    }

    TEST_F(LoggerCallsTest, WritesNothingForAnEmptyStream)
    {
        static_cast<void>(m_logger.infoStream());
        m_logger.infoStream() << "";

        EXPECT_THAT(m_output.lines(), IsEmpty());
    }

    TEST_F(LoggerCallsTest, FormatsNothingWhenOff)
    {
        int count = 0;
        const CountingText text(count);

        m_logger.debug("{}", text);
        m_logger.debugStream() << text;
        m_logger.log(LogsLevel::DEBG, "{}", text);
        m_logger.logStream(LogsLevel::DEBG) << text;
        m_logger.logStream(LogsLevel::NONE) << text;
        EXPECT_EQ(count, 0);
        EXPECT_THAT(m_output.lines(), IsEmpty());

        m_logger.info("{}", text);
        m_logger.infoStream() << text;
        EXPECT_EQ(count, 2);
        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] text", "[INFO] [app] text"));
    }

    TEST_F(LoggerCallsTest, ChecksTheLevelOfAStreamWhenItIsBuilt)
    {
        {
            auto on = m_logger.infoStream();
            auto off = m_logger.debugStream();
            m_logger.setLevel(LogsLevel::ERR);
            on << "on";
            m_logger.setLevel(LogsLevel::TRACE);
            off << "off";
        }

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] on"));
    }

} // namespace
} // namespace act::logger
