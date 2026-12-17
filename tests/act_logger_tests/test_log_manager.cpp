// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_log_manager.cpp
 * @brief Unit tests for the outputs of a manager, and for its use from several threads.
 */

#include "act_logger/log_manager.hpp"

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_level_rule.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"
#include "recording_log_output.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <deque>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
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

    /** @brief Writes `path: message` */
    class ShortLayout final : public AbsLogLayout
    {
      public:
        void write(LineText &line,
                   LogsLevel::Enum /*level*/,
                   std::string_view path,
                   std::string_view message) const override
        {
            line.append(path);
            line.append(": ");
            line.append(message);
        }
    };

    /** @brief Writes each character apart, so that two lines written at once get mixed */
    class SlowOutput final : public AbsLogOutput
    {
      public:
        using AbsLogOutput::AbsLogOutput;

        void write(LogsLevel::Enum /*level*/, std::string_view line) override
        {
            for (const char character : line)
            {
                m_text.push_back(character);
            }
            m_text.push_back('\n');
        }

        [[nodiscard]] const std::string &text() const
        {
            return m_text;
        }

      private:
        std::string m_text;
    };

    class LogManagerTest : public testing::Test
    {
      protected:
        DefaultLogLayout m_layout;
        RecordingLogOutput m_output{m_layout};
    };

    TEST_F(LogManagerTest, GivesEachOutputItsLevelAndLayout)
    {
        const ShortLayout shortLayout;
        RecordingLogOutput errors(shortLayout, LogsLevel::ERR);
        LogManager manager;
        manager.addOutput(m_output);
        manager.addOutput(errors);
        const Logger root("app", manager);

        root.info("started");
        root.error("stalled");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] started", "[ERROR] [app] stalled"));
        EXPECT_THAT(errors.lines(), ElementsAre("app: stalled"));
    }

    TEST_F(LogManagerTest, ChangesTheLevelOfAnOutput)
    {
        LogManager manager;
        manager.addOutput(m_output);
        const Logger root("app", manager);

        m_output.setMinLevel(LogsLevel::ERR);
        EXPECT_FALSE(root.wouldBeLogged(LogsLevel::WARNING));
        EXPECT_TRUE(root.wouldBeLogged(LogsLevel::ERR));
        root.warning("text");

        m_output.setMinLevel(LogsLevel::NONE);
        root.fatal("text");

        EXPECT_THAT(m_output.lines(), IsEmpty());
    }

    TEST_F(LogManagerTest, WritesNothingWithoutOutput)
    {
        LogManager manager;
        const Logger root("app", manager);

        root.fatal("lost");
        EXPECT_FALSE(root.wouldBeLogged(LogsLevel::FATAL));

        manager.addOutput(m_output);
        EXPECT_TRUE(root.wouldBeLogged(LogsLevel::FATAL));
        EXPECT_THAT(m_output.lines(), IsEmpty());
    }

    TEST_F(LogManagerTest, IgnoresAnOutputAddedTwice)
    {
        RecordingLogOutput second(m_layout);
        LogManager manager;
        manager.addOutput(m_output);
        manager.addOutput(second);
        manager.addOutput(m_output);
        manager.addOutput(second);

        Logger("app", manager).info("text");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] text"));
        EXPECT_THAT(second.lines(), ElementsAre("[INFO] [app] text"));
    }

    TEST_F(LogManagerTest, LeavesTheOutputsOfAPreviousManager)
    {
        RecordingLogOutput second(m_layout);
        {
            LogManager previous;
            previous.addOutput(m_output);
            previous.addOutput(second);
        }
        LogManager manager;
        manager.addOutput(m_output);

        Logger("app", manager).info("text");

        EXPECT_THAT(m_output.lines(), ElementsAre("[INFO] [app] text"));
        EXPECT_THAT(second.lines(), IsEmpty());
    }

    TEST_F(LogManagerTest, NeverMixesTheLinesOfTwoThreads)
    {
        constexpr int LINES_NB = 1000;
        constexpr std::array<std::string_view, 4> NAMES{"a", "b", "c", "d"};
        SlowOutput output(m_layout);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);

        std::vector<std::thread> threads;
        threads.reserve(NAMES.size());
        for (const std::string_view name : NAMES)
        {
            threads.emplace_back([&root, name] {
                const Logger logger(name, root);
                for (int idx = 0; idx < LINES_NB; ++idx)
                {
                    logger.info("a text long enough to be cut by another");
                }
            });
        }
        for (auto &thread : threads)
        {
            thread.join();
        }

        std::map<std::string, int> counts;
        std::istringstream lines(output.text());
        for (std::string line; std::getline(lines, line);)
        {
            ++counts[line];
        }
        EXPECT_THAT(
            counts,
            ElementsAre(
                testing::Pair("[INFO] [app/a] a text long enough to be cut by another", LINES_NB),
                testing::Pair("[INFO] [app/b] a text long enough to be cut by another", LINES_NB),
                testing::Pair("[INFO] [app/c] a text long enough to be cut by another", LINES_NB),
                testing::Pair("[INFO] [app/d] a text long enough to be cut by another", LINES_NB)));
    }

    TEST_F(LogManagerTest, CreatesAndDestroysFromAnyThread)
    {
        constexpr int LOGGERS_NB = 2000;
        constexpr std::size_t RULES_NB = 20;
        // Several, since a rule added again does nothing
        std::deque<LogLevelRule> rules;
        for (std::size_t idx = 0; idx < RULES_NB; ++idx)
        {
            rules.emplace_back("app/motor", LogsLevel::ERR);
        }
        LogManager manager;
        manager.addOutput(m_output);
        Logger root("app", manager);
        std::atomic<int> running{2};

        const auto createAndDestroy = [&root, &running] {
            for (int idx = 0; idx < LOGGERS_NB; ++idx)
            {
                const Logger motor("motor", root);
                const Logger phase("phase", motor);
                phase.info("text");
            }
            --running;
        };
        std::thread first(createAndDestroy);
        std::thread second(createAndDestroy);
        std::thread setter([&] {
            auto nextRule = rules.begin();
            while (running > 0)
            {
                if (nextRule != rules.end())
                {
                    manager.addRule(*nextRule);
                    ++nextRule;
                }
                root.setLevel(LogsLevel::TRACE);
                m_output.setMinLevel(LogsLevel::DEBG);
                manager.setLevel("app/motor", LogsLevel::DEBG);
                manager.setLevel("app/motor/phase", LogsLevel::WARNING);
            }
        });
        first.join();
        second.join();
        setter.join();

        EXPECT_FALSE(manager.setLevel("app/motor", LogsLevel::DEBG));
        EXPECT_FALSE(manager.setLevel("app/motor/phase", LogsLevel::DEBG));
        EXPECT_TRUE(manager.setLevel("app", LogsLevel::DEBG));
    }

    TEST_F(LogManagerTest, AddsAnOutputWhileAThreadLogs)
    {
        RecordingLogOutput output(m_layout);
        LogManager manager;
        const Logger root("app", manager);
        std::thread writer([&root] {
            while (!root.wouldBeLogged(LogsLevel::INFO))
            {
                std::this_thread::yield();
            }
            root.info("text");
        });

        manager.addOutput(output);
        writer.join();

        EXPECT_THAT(output.lines(), ElementsAre("[INFO] [app] text"));
    }

} // namespace
} // namespace act::logger
