// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_log_levels.cpp
 * @brief Unit tests for the level of a logger: its own, the one of its parent, by path and by rule.
 */

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_level_rule.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "recording_log_output.hpp"

#include <string>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using foundation::LogsLevel;
    using testing::ElementsAre;
    using testing::IsEmpty;

    class LogLevelsTest : public testing::Test
    {
      protected:
        LogLevelsTest()
        {
            m_manager.addOutput(m_output);
        }

        /** @brief Check the lowest level a logger writes */
        static void ExpectLevel(const Logger &logger, LogsLevel::Enum level)
        {
            for (int other = LogsLevel::TRACE; other < LogsLevel::NONE; ++other)
            {
                EXPECT_EQ(logger.wouldBeLogged(static_cast<LogsLevel::Enum>(other)), other >= level)
                    << other;
            }
        }

        DefaultLogLayout m_layout;
        RecordingLogOutput m_output{m_layout};
        LogManager m_manager;
    };

    TEST_F(LogLevelsTest, StartsAtInfo)
    {
        const Logger root("app", m_manager);
        const Logger motor("motor", root);

        ExpectLevel(root, LogsLevel::INFO);
        ExpectLevel(motor, LogsLevel::INFO);
    }

    TEST_F(LogLevelsTest, FollowsTheLevelOfItsParent)
    {
        Logger root("app", m_manager);
        const Logger motor("motor", root);
        const Logger phase("phase", motor);

        root.setLevel(LogsLevel::DEBG);
        motor.debug("text");
        phase.debug("text");

        EXPECT_THAT(m_output.lines(),
                    ElementsAre("[DEBUG] [app/motor] text", "[DEBUG] [app/motor/phase] text"));
    }

    TEST_F(LogLevelsTest, KeepsItsOwnLevel)
    {
        Logger root("app", m_manager);
        Logger motor("motor", root);

        motor.setLevel(LogsLevel::ERR);
        root.setLevel(LogsLevel::TRACE);
        motor.info("text");

        EXPECT_THAT(m_output.lines(), IsEmpty());
        ExpectLevel(motor, LogsLevel::ERR);
    }

    TEST_F(LogLevelsTest, SetsALevelByPath)
    {
        const Logger app("app", m_manager);
        const Logger motor("motor", app);
        const Logger phase("phase", motor);
        const Logger test("test", m_manager);
        const Logger otherMotor("motor", test);

        EXPECT_TRUE(m_manager.setLevel("app/motor", LogsLevel::DEBG));

        ExpectLevel(motor, LogsLevel::DEBG);
        ExpectLevel(phase, LogsLevel::DEBG);
        ExpectLevel(app, LogsLevel::INFO);
        ExpectLevel(otherMotor, LogsLevel::INFO);
    }

    TEST_F(LogLevelsTest, SetsEveryLoggerOfAPath)
    {
        const Logger app("app", m_manager);
        const Logger first("motor", app);
        const Logger second("motor", app);

        EXPECT_TRUE(m_manager.setLevel("app/motor", LogsLevel::DEBG));

        ExpectLevel(first, LogsLevel::DEBG);
        ExpectLevel(second, LogsLevel::DEBG);
    }

    TEST_F(LogLevelsTest, RefusesAnUnknownPath)
    {
        const Logger app("app", m_manager);
        const Logger led("gpio/led", app);

        EXPECT_FALSE(m_manager.setLevel("nothing", LogsLevel::DEBG));
        EXPECT_FALSE(m_manager.setLevel("", LogsLevel::DEBG));
        EXPECT_FALSE(m_manager.setLevel("ap", LogsLevel::DEBG));
        // The start of a name is not a logger
        EXPECT_FALSE(m_manager.setLevel("app/gpio", LogsLevel::DEBG));

        ExpectLevel(app, LogsLevel::INFO);
        ExpectLevel(led, LogsLevel::INFO);
    }

    TEST_F(LogLevelsTest, RefusesThePathOfADestroyedLogger)
    {
        const Logger app("app", m_manager);
        {
            const Logger motor("motor", app);
        }

        EXPECT_FALSE(m_manager.setLevel("app/motor", LogsLevel::DEBG));
        EXPECT_TRUE(m_manager.setLevel("app", LogsLevel::DEBG));
    }

    TEST_F(LogLevelsTest, AppliesARuleAddedBeforeTheLogger)
    {
        LogLevelRule rule("app/motor", LogsLevel::DEBG);
        m_manager.addRule(rule);

        const Logger app("app", m_manager);
        const Logger motor("motor", app);
        const Logger motorized("motorized", app);
        motor.debug("text");

        EXPECT_THAT(m_output.lines(), ElementsAre("[DEBUG] [app/motor] text"));
        ExpectLevel(app, LogsLevel::INFO);
        ExpectLevel(motorized, LogsLevel::INFO);
    }

    TEST_F(LogLevelsTest, CopiesThePathOfARule)
    {
        std::string path("app");
        LogLevelRule rule(path, LogsLevel::DEBG);
        path = "xxx";
        m_manager.addRule(rule);

        const Logger app("app", m_manager);

        ExpectLevel(app, LogsLevel::DEBG);
    }

    TEST_F(LogLevelsTest, AppliesTheMostPreciseRule)
    {
        for (const bool preciseFirst : {true, false})
        {
            LogManager manager;
            manager.addOutput(m_output);
            LogLevelRule precise("app/motor", LogsLevel::DEBG);
            LogLevelRule general("app", LogsLevel::WARNING);
            manager.addRule(preciseFirst ? precise : general);
            manager.addRule(preciseFirst ? general : precise);

            const Logger app("app", manager);
            const Logger motor("motor", app);

            ExpectLevel(app, LogsLevel::WARNING);
            ExpectLevel(motor, LogsLevel::DEBG);
        }
    }

    TEST_F(LogLevelsTest, AppliesARuleToTheLoggersThatExist)
    {
        for (const bool preciseFirst : {true, false})
        {
            LogManager manager;
            manager.addOutput(m_output);
            const Logger app("app", manager);
            const Logger motor("motor", app);
            const Logger phase("phase", motor);
            LogLevelRule precise("app/motor", LogsLevel::DEBG);
            LogLevelRule general("app", LogsLevel::WARNING);

            manager.addRule(preciseFirst ? precise : general);
            manager.addRule(preciseFirst ? general : precise);

            ExpectLevel(app, LogsLevel::WARNING);
            ExpectLevel(motor, LogsLevel::DEBG);
            ExpectLevel(phase, LogsLevel::DEBG);
        }
    }

    TEST_F(LogLevelsTest, AppliesARuleToChildrenOfAName)
    {
        LogLevelRule rule("app/gpio", LogsLevel::DEBG);
        m_manager.addRule(rule);

        const Logger app("app", m_manager);
        const Logger led("gpio/led", app);
        const Logger other("gpio2/led", app);

        ExpectLevel(led, LogsLevel::DEBG);
        ExpectLevel(other, LogsLevel::INFO);
    }

    TEST_F(LogLevelsTest, FollowsAParentThatHasTheRule)
    {
        LogLevelRule rule("app", LogsLevel::DEBG);
        m_manager.addRule(rule);
        Logger app("app", m_manager);
        const Logger motor("motor", app);

        app.setLevel(LogsLevel::ERR);

        ExpectLevel(motor, LogsLevel::ERR);
    }

    TEST_F(LogLevelsTest, AppliesTheLastOfTwoRulesOfAPath)
    {
        const Logger before("app", m_manager);
        LogLevelRule first("app", LogsLevel::DEBG);
        LogLevelRule last("app", LogsLevel::ERR);
        m_manager.addRule(first);
        m_manager.addRule(last);
        const Logger after("app", m_manager);

        ExpectLevel(before, LogsLevel::ERR);
        ExpectLevel(after, LogsLevel::ERR);
    }

    TEST_F(LogLevelsTest, IgnoresARuleAddedTwice)
    {
        LogLevelRule first("app", LogsLevel::DEBG);
        LogLevelRule second("test", LogsLevel::ERR);
        m_manager.addRule(first);
        m_manager.addRule(second);
        m_manager.addRule(first);

        const Logger app("app", m_manager);
        const Logger test("test", m_manager);

        ExpectLevel(app, LogsLevel::DEBG);
        ExpectLevel(test, LogsLevel::ERR);
    }

} // namespace
} // namespace act::logger
