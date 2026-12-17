// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_logger_std.cpp
 * @brief Unit tests for what a logger only does with the std engine.
 */

#include <act_foundation/logger/logs_level.hpp>

#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "act_logger/text.hpp"
#include "recording_log_output.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using testing::ElementsAre;
    using testing::IsEmpty;

    class ThrowingLayout final : public AbsLogLayout
    {
      public:
        void write(LineText & /*line*/,
                   foundation::LogsLevel::Enum /*level*/,
                   std::string_view /*path*/,
                   std::string_view /*message*/) const override
        {
            throw std::runtime_error("layout");
        }
    };

    class ThrowingOutput final : public AbsLogOutput
    {
      public:
        using AbsLogOutput::AbsLogOutput;

        void write(foundation::LogsLevel::Enum /*level*/, std::string_view /*line*/) override
        {
            throw std::runtime_error("output");
        }
    };

    TEST(LoggerStdTest, GoesOnWhenAnOutputThrows)
    {
        const DefaultLogLayout layout;
        const ThrowingLayout throwingLayout;
        ThrowingOutput throwing(layout);
        RecordingLogOutput withoutLayout(throwingLayout);
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(throwing);
        manager.addOutput(withoutLayout);
        manager.addOutput(output);
        const Logger root("app", manager);

        EXPECT_NO_THROW(root.info("a"));
        EXPECT_NO_THROW(root.info("b"));

        EXPECT_THAT(withoutLayout.lines(), IsEmpty());
        EXPECT_THAT(output.lines(), ElementsAre("[INFO] [app] a", "[INFO] [app] b"));
    }

    TEST(LoggerStdTest, HasNoLimit)
    {
        const DefaultLogLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const std::string message(10000, 'x');

        Logger("app", manager).info(message);

        EXPECT_THAT(output.lines(), ElementsAre("[INFO] [app] " + message));
    }

} // namespace
} // namespace act::logger
