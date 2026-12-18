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

#include <ios>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace act::logger
{
namespace
{

    using testing::ElementsAre;

    struct OnlyStreamable
    {
    };

    [[maybe_unused]] std::ostream &operator<<(std::ostream &stream,
                                              const OnlyStreamable & /*value*/)
    {
        return stream;
    }

    enum class Color
    {
        RED
    };

    template <typename TStream, typename T>
    concept CanStream = requires(TStream &stream, const T &value) { stream << value; };

    template <typename TStream>
    concept HasStandardStream = requires(TStream &stream) { stream.getStream(); };

    template <typename TStream>
    concept CanEndALine = requires(TStream &stream) { stream << std::endl; };

    /** @brief True for a stream that only takes what this engine writes */
    template <typename TStream>
    concept IsFixedStream =
        CanStream<TStream, int> && CanStream<TStream, float> &&
        CanStream<TStream, std::string_view> && !CanStream<TStream, OnlyStreamable> &&
        !CanStream<TStream, Color> && !CanStream<TStream, int *> &&
        !CanStream<TStream, std::ios_base &(std::ios_base &)> && !CanEndALine<TStream> &&
        !HasStandardStream<TStream>;

    // The same when the level is below the minimum of the build
    static_assert(IsFixedStream<decltype(std::declval<const Logger &>().infoStream())>);
    static_assert(IsFixedStream<decltype(std::declval<const Logger &>().debugStream())>);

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

    TEST(LoggerFixedTest, CutsALongFormatAndALongStream)
    {
        const DefaultLogLayout layout;
        RecordingLogOutput output(layout);
        LogManager manager;
        manager.addOutput(output);
        const Logger root("app", manager);
        const std::string message(MESSAGE_LENGTH, 'x');

        root.info("{}{}", message, 1);
        root.infoStream() << message << 1 << "end";

        const std::string line = "[INFO] [app] " + std::string(MESSAGE_LENGTH - 3, 'x') + "...";
        EXPECT_THAT(output.lines(), ElementsAre(line, line));
    }

} // namespace
} // namespace act::logger
