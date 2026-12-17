// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_logger_fixed.cpp
 * @brief Unit tests for what a logger only does with the fixed engine.
 */

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/abs_log_layout.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"
#include "recording_log_output.hpp"

#include <string>
#include <string_view>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using testing::ElementsAre;

    /** @brief Ends the line with a text, as the end of a colour does */
    class EndedLayout final : public AbsLogLayout
    {
      public:
        void write(LineText &line,
                   foundation::LogsLevel::Enum /*level*/,
                   std::string_view path,
                   std::string_view message) const override
        {
            line.append(path);
            line.append(message);
            line.append("<end>");
        }
    };

    TEST(LoggerFixedTest, CutsALongMessageAndKeepsTheEndOfTheLayout)
    {
        const EndedLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const std::string name(NAME_LENGTH, 'a');
        const Logger first(name, manager);
        const Logger second(name, first);
        const Logger third(name, second);

        third.info(std::string(MESSAGE_LENGTH + 1, 'x'));

        const std::string path = (name + "/" + name + "/" + name).substr(0, PATH_LENGTH);
        EXPECT_THAT(output.lines(),
                    ElementsAre(path + std::string(MESSAGE_LENGTH - 3, 'x') + "..." + "<end>"));
    }

    TEST(LoggerFixedTest, WritesAMessageThatJustFits)
    {
        const DefaultLogLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const std::string message(MESSAGE_LENGTH, 'x');

        Logger("app", manager).info(message);

        EXPECT_THAT(output.lines(), ElementsAre("[INFO] [app] " + message));
    }

} // namespace
} // namespace act::logger
