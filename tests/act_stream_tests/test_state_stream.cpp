// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_state_stream.cpp
 * @brief The state stream in one thread: its value, and a nested emission that ends the outer
 *        delivery.
 */

#include "act_stream/abs_state_stream.hpp"
#include "act_stream/state_stream.hpp"
#include "act_stream/stream_subscription.hpp"

#include <array>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    /** @brief The calls seen, each "<name><value>" */
    using Log = std::vector<std::string>;

    /** @brief A subscription the test can destroy, rebind or move */
    using Holder = std::optional<StreamSubscription<int>>;

    /** @brief The value of a state stream before any emission */
    constexpr int INITIAL = 7;

    /** @brief A callback that only writes its name and the value in the log */
    struct Probe
    {
        /** @brief Where the call is written */
        Log *log;

        /** @brief The callback's name */
        const char *name;
    };

    /** @brief A state stream, a log, the holders and the probes of one test */
    class StateStreamTest : public ::testing::Test
    {
      protected:
        /**
         * @brief Writes a call in the log
         * @param name The callback's name
         * @param value The value it received
         */
        void note(const char *name, int value)
        {
            m_log.push_back(name + std::to_string(value));
        }

        /**
         * @brief The log since the last take(), which is then empty
         * @return The calls seen
         */
        Log take()
        {
            Log log;
            log.swap(m_log);
            return log;
        }

        /**
         * @brief Subscribes a callback that only writes its name
         * @param name The callback's name, a literal
         * @return The subscription
         */
        StreamSubscription<int> probe(const char *name)
        {
            const Probe *probe = &m_probes.emplace_back(Probe{.log = &m_log, .name = name});
            return m_stream.subscribe([probe](const int &value) {
                probe->log->push_back(probe->name + std::to_string(value));
            });
        }

        /** @brief The stream under test */
        StateStream<int> m_stream{INITIAL};

        /** @brief The calls seen */
        Log m_log;

        /** @brief The probes, at stable addresses */
        std::deque<Probe> m_probes;

        /** @brief a, b, c, d */
        std::array<Holder, 4> m_holders;

        /** @brief a */
        Holder &m_a = m_holders.at(0);

        /** @brief b */
        Holder &m_b = m_holders.at(1);

        /** @brief c */
        Holder &m_c = m_holders.at(2);

        /** @brief d */
        Holder &m_d = m_holders.at(3);
    };

    TEST_F(StateStreamTest, ValueIsTheInitialOneFirst)
    {
        const AbsStateStream<int> &readSide = m_stream;

        EXPECT_EQ(m_stream.value(), INITIAL);
        EXPECT_EQ(readSide.value(), INITIAL);
    }

    TEST_F(StateStreamTest, ValueIsTheLastEmitted)
    {
        m_stream.emit(1);
        m_stream.emit(2);

        EXPECT_EQ(m_stream.value(), 2);
    }

    TEST_F(StateStreamTest, NothingIsReplayedOnSubscribe)
    {
        m_stream.emit(1);
        m_a = probe("a");

        EXPECT_EQ(take(), Log{});
        EXPECT_EQ(m_stream.value(), 1);
    }

    // Each callback writes the value it receives and value(): a, called for 3, emits 4, then
    // reads value() again. b is not called for 3: the outer delivery ends.
    TEST_F(StateStreamTest, ValueIsStoredBeforeTheDelivery)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            note("=", m_stream.value());
        });
        m_stream.emit(3);
        EXPECT_EQ(take(), (Log{"a3", "=3"}));

        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            note("=", m_stream.value());
            if (value == 3)
            {
                m_stream.emit(4);
                note("after=", m_stream.value());
            }
        });
        m_b = m_stream.subscribe([this](const int &value) {
            note("b", value);
            note("=", m_stream.value());
        });
        m_stream.emit(3);
        EXPECT_EQ(take(), (Log{"a3", "=3", "a4", "=4", "b4", "=4", "after=4"}));
    }

    TEST_F(StateStreamTest, NestedEmitStopsTheOuterDelivery)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (value == 1)
            {
                m_stream.emit(2);
            }
        });
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "c2"}));
        EXPECT_EQ(m_stream.value(), 2);
    }

    TEST_F(StateStreamTest, NestedEmitWithDetachesEndsEveryoneOnTheLastValue)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (value == 1)
            {
                m_stream.emit(2);
            }
        });
        m_b = m_stream.subscribe([this](const int &value) {
            note("b", value);
            if (value == 2)
            {
                m_c->cancel();
            }
        });
        m_c = probe("c");
        m_d = probe("d");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "d2"}));
        EXPECT_EQ(m_stream.value(), 2);
    }

    TEST_F(StateStreamTest, StateStreamDestroyedBeforeItsSubscriptionsLeavesThemEmpty)
    {
        std::optional<StateStream<int>> stream(std::in_place, INITIAL);
        const Probe probeA{.log = &m_log, .name = "a"};
        const auto record = [&probeA](const int &value) {
            probeA.log->push_back(probeA.name + std::to_string(value));
        };
        m_a = stream->subscribe(record);
        m_b = stream->subscribe(record);
        m_c = stream->subscribe(record);
        stream->emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a1", "a1"}));

        stream.reset();

        m_a->cancel();
        m_d.emplace(std::move(*m_b));
        *m_c = std::move(*m_d);
        m_a.reset();
        m_b.reset();
        m_c.reset();
        m_d.reset();
        EXPECT_EQ(take(), Log{});
    }

} // namespace
} // namespace act::stream
