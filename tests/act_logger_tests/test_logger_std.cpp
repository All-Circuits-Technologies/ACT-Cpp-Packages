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

#include <iomanip>
#include <ios>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using foundation::LogsLevel;
    using testing::ElementsAre;
    using testing::IsEmpty;

    struct Throwing
    {
    };

    std::ostream &operator<<(std::ostream &stream, const Throwing & /*value*/)
    {
        stream << "a";
        throw std::runtime_error("operator<<");
    }

    std::ostream &writeDash(std::ostream &stream)
    {
        return stream << '-';
    }

    enum class Color
    {
        RED
    };

    template <typename TStream, typename T>
    concept CanStream = requires(TStream &stream, const T &value) { stream << value; };

    // A stream takes the same types when its level is below the minimum of the build
    using OnStream = decltype(std::declval<const Logger &>().infoStream());
    using OffStream = decltype(std::declval<const Logger &>().debugStream());
    static_assert(CanStream<OnStream, Throwing> && CanStream<OffStream, Throwing>);
    static_assert(!CanStream<OnStream, Color> && !CanStream<OffStream, Color>);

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

    TEST(LoggerStdTest, SurvivesATypeThatThrows)
    {
        const DefaultLogLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);

        EXPECT_NO_THROW(root.infoStream() << "v " << Throwing{} << "b");
        EXPECT_NO_THROW(root.infoStream() << "next");

        EXPECT_THAT(output.lines(), ElementsAre("[INFO] [app] v ab", "[INFO] [app] next"));
    }

    TEST(LoggerStdTest, TakesTheManipulatorsAndTheStream)
    {
        const DefaultLogLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);

        constexpr int byte = 255;
        // NOLINTNEXTLINE(performance-avoid-endl): a project may write it
        root.infoStream() << std::hex << byte << writeDash << std::setw(3) << 1 << std::endl;
        root.infoStream().getStream() << "a" << 1;
        {
            auto stream = root.infoStream();
            stream << "b";
            stream.getStream() << "c";
            stream << "d";
        }

        EXPECT_THAT(output.lines(),
                    ElementsAre("[INFO] [app] ff-  1\n", "[INFO] [app] a1", "[INFO] [app] bcd"));
    }

    TEST(LoggerStdTest, LetsAStreamThatIsOffBeUsed)
    {
        const DefaultLogLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);

        root.debugStream().getStream() << "x";
        root.logStream(LogsLevel::DEBG).getStream() << "x";
        {
            auto stream = root.debugStream();
            // NOLINTNEXTLINE(performance-avoid-endl): a project may write it
            stream << std::hex << Throwing{} << writeDash << std::endl;
            stream.getStream() << "x";
            stream << "y";
            EXPECT_EQ(stream.getStream().view(), "x");
        }

        EXPECT_THAT(output.lines(), IsEmpty());
    }

} // namespace
} // namespace act::logger
