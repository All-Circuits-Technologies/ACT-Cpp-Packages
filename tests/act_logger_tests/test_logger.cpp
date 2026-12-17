// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_logger.cpp
 * @brief Unit tests for what a logger writes: its path, its message and its level.
 */

#include "act_logger/logger.hpp"

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/text.hpp"
#include "recording_log_output.hpp"

#include <string>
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

    // The parent must outlive its child: a temporary is refused
    static_assert(std::is_constructible_v<Logger, std::string_view, const Logger &>);
    static_assert(!std::is_constructible_v<Logger, std::string_view, Logger>);
    static_assert(!std::is_constructible_v<Logger, std::string_view, const Logger>);

    class LoggerTest : public testing::Test
    {
      protected:
        LoggerTest()
        {
            m_manager.addOutput(m_output);
        }

        DefaultLogLayout m_layout;
        RecordingLogOutput m_output{m_layout};
        LogManager m_manager;
    };

    TEST_F(LoggerTest, WritesTheDefaultLayout)
    {
        const Logger root("app", m_manager);
        const Logger motor("motor", root);

        root.info("started");
        motor.error("stalled");

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [app] started", "[ERROR] [app/motor] stalled"));
    }

    TEST_F(LoggerTest, GivesItsLevelToEachCall)
    {
        Logger root("app", m_manager);
        root.setLevel(LogsLevel::TRACE);

        root.trace("a");
        root.debug("b");
        root.info("c");
        root.warning("d");
        root.error("e");
        root.fatal("f");

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[TRACE] [app] a",
                                "[DEBUG] [app] b",
                                "[INFO] [app] c",
                                "[WARN] [app] d",
                                "[ERROR] [app] e",
                                "[FATAL] [app] f"));
        EXPECT_THAT(m_output.levels(),
                    ElementsAre(LogsLevel::TRACE,
                                LogsLevel::DEBG,
                                LogsLevel::INFO,
                                LogsLevel::WARNING,
                                LogsLevel::ERR,
                                LogsLevel::FATAL));
    }

    TEST_F(LoggerTest, LeavesOutAnEmptyRootName)
    {
        const Logger root("", m_manager);
        const Logger net("net", root);

        root.info("text");
        net.info("text");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] text", "[INFO] [net] text"));
    }

    TEST_F(LoggerTest, LeavesOutAnEmptyChildName)
    {
        const Logger root("app", m_manager);
        const Logger unnamed("", root);
        const Logger motor("motor", unnamed);

        unnamed.info("a");
        motor.info("b");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] a", "[INFO] [app/motor] b"));
    }

    TEST_F(LoggerTest, CopiesItsName)
    {
        std::string name("motor");
        const Logger root(name, m_manager);
        name = "other";

        root.info("text");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [motor] text"));
    }

    TEST_F(LoggerTest, CutsALongName)
    {
        const Logger root(std::string(NAME_LENGTH, 'a') + "bbbbbbbb", m_manager);

        root.info("text");

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [" + std::string(NAME_LENGTH, 'a') + "] text"));
    }

    TEST_F(LoggerTest, CutsALongPath)
    {
        const std::string name(NAME_LENGTH, 'a');
        const Logger first(name, m_manager);
        const Logger second(name, first);
        const Logger third(name, second);

        third.info("text");

        const std::string path = name + "/" + name + "/" + name;
        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[INFO] [" + path.substr(0, PATH_LENGTH) + "] text"));
    }

    TEST_F(LoggerTest, AcceptsASlashInAName)
    {
        const Logger root("app", m_manager);
        const Logger led("gpio/led", root);

        led.info("text");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app/gpio/led] text"));
    }

    TEST_F(LoggerTest, TreatsBracesAsText)
    {
        const Logger root("app", m_manager);

        root.info("{\"a\":1} {}");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] {\"a\":1} {}"));
    }

    TEST_F(LoggerTest, IgnoresTheLevelNone)
    {
        Logger root("app", m_manager);

        root.log(LogsLevel::NONE, "x");
        EXPECT_FALSE(root.wouldBeLogged(LogsLevel::NONE));

        root.setLevel(LogsLevel::NONE);
        root.fatal("x");
        root.log(LogsLevel::NONE, "x");
        EXPECT_FALSE(root.wouldBeLogged(LogsLevel::FATAL));

        EXPECT_THAT(m_output.lines(), IsEmpty());
    }

#ifndef NDEBUG
    TEST_F(LoggerTest, AssertsThatItHasNoChildWhenDestroyed)
    {
        EXPECT_DEATH(
            {
                auto *parent = new Logger("app", m_manager);
                const Logger child("motor", *parent);
                delete parent;
            },
            "children");
    }
#endif

} // namespace
} // namespace act::logger
