// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_stream.cpp
 * @brief The event stream in one thread: the order, the detaches, the moves and the nested
 *        emissions, from the owner and from the callbacks.
 */

#include "act_stream/stream.hpp"
#include "act_stream/stream_subscription.hpp"

#include <array>
#include <deque>
#include <optional>
#include <stdexcept>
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

    /** @brief A callback that only writes its name and the value in the log */
    struct Probe
    {
        /** @brief Where the call is written */
        Log *log;

        /** @brief The callback's name */
        const char *name;
    };

    /** @brief A stream, a log, the holders and the probes of one test */
    class StreamTest : public ::testing::Test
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
        Stream<int> m_stream;

        /** @brief The calls seen */
        Log m_log;

        /** @brief The probes, at stable addresses */
        std::deque<Probe> m_probes;

        /** @brief a, b, c, d */
        std::array<Holder, 4> m_holders;

        /** @brief Where a subscription is moved to */
        Holder m_other;

        /** @brief n, taken by a callback */
        Holder m_new;

        /** @brief a */
        Holder &m_a = m_holders.at(0);

        /** @brief b */
        Holder &m_b = m_holders.at(1);

        /** @brief c */
        Holder &m_c = m_holders.at(2);

        /** @brief d */
        Holder &m_d = m_holders.at(3);
    };

    TEST_F(StreamTest, SubscribersAreCalledInTheOrderTheySubscribed)
    {
        m_a = probe("a");
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);

        EXPECT_EQ(take(), (Log{"a1", "b1", "c1"}));
    }

    TEST_F(StreamTest, NothingIsReplayedOnSubscribe)
    {
        m_stream.emit(1);
        m_a = probe("a");
        EXPECT_EQ(take(), Log{});

        m_stream.emit(2);
        EXPECT_EQ(take(), Log{"a2"});
    }

    TEST_F(StreamTest, CancelStopsTheDeliveries)
    {
        m_a = probe("a");
        m_b = probe("b");
        m_stream.emit(1);
        m_a->cancel();
        m_stream.emit(2);

        EXPECT_EQ(take(), (Log{"a1", "b1", "b2"}));
    }

    TEST_F(StreamTest, CancelTwiceIsHarmless)
    {
        m_a = probe("a");
        m_b = probe("b");
        m_a->cancel();
        m_a->cancel();
        m_stream.emit(1);

        EXPECT_EQ(take(), Log{"b1"});
    }

    TEST_F(StreamTest, MoveKeepsThePlaceInTheOrder)
    {
        m_a = probe("a");
        m_b = probe("b");
        m_c = probe("c");
        const StreamSubscription<int> moved(std::move(*m_b));

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1", "c1"}));

        // The holder moved from is empty: neither its cancel() nor its destruction detaches.
        m_b->cancel();
        m_b.reset();
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "b2", "c2"}));
    }

    TEST_F(StreamTest, MoveAssignCancelsWhatTheTargetHeld)
    {
        m_a = probe("a");
        m_b = probe("b");
        *m_a = std::move(*m_b);

        m_stream.emit(1);
        EXPECT_EQ(take(), Log{"b1"});

        m_b.reset();
        m_stream.emit(2);
        EXPECT_EQ(take(), Log{"b2"});
    }

    TEST_F(StreamTest, SelfMoveAssignKeepsTheSubscription)
    {
        m_a = probe("a");
        StreamSubscription<int> &alias = *m_a;
        *m_a = std::move(alias);

        m_stream.emit(1);
        EXPECT_EQ(take(), Log{"a1"});
    }

    TEST_F(StreamTest, MoveAcrossTwoStreams)
    {
        Stream<int> second;
        const Probe probeB{.log = &m_log, .name = "b"};
        m_a = probe("a");
        m_b = second.subscribe([&probeB](const int &value) {
            probeB.log->push_back(probeB.name + std::to_string(value));
        });

        *m_a = std::move(*m_b);

        m_stream.emit(1);
        EXPECT_EQ(take(), Log{});
        second.emit(2);
        EXPECT_EQ(take(), Log{"b2"});
        m_a.reset();
    }

    TEST_F(StreamTest, CallbackCancelsItself)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_a->cancel();
        });
        m_b = probe("b");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), Log{"b2"});
    }

    TEST_F(StreamTest, CallbackCancelsItselfTwice)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_a->cancel();
            m_a->cancel();
        });

        m_stream.emit(1);
        EXPECT_EQ(take(), Log{"a1"});
        m_stream.emit(2);
        EXPECT_EQ(take(), Log{});

        m_a->cancel();
        m_stream.emit(3);
        EXPECT_EQ(take(), Log{});
    }

    TEST_F(StreamTest, CallbackDestroysItsOwnSubscription)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_a.reset();
        });
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1", "c1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"b2", "c2"}));
    }

    TEST_F(StreamTest, CallbackRebindsItsOwnSubscription)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_a = probe("n");
        });
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1", "c1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"b2", "c2", "n2"}));

        m_a.reset();
        m_stream.emit(3);
        EXPECT_EQ(take(), (Log{"b3", "c3"}));
    }

    TEST_F(StreamTest, CallbackRebindsTheNextOne)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (value == 1)
            {
                m_b = probe("n");
            }
        });
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "c1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "c2", "n2"}));
    }

    TEST_F(StreamTest, CallbackCancelsTheNextOne)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_b->cancel();
        });
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "c1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "c2"}));
    }

    TEST_F(StreamTest, CallbackDestroysTheNextOne)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_b.reset();
        });
        m_b = probe("b");
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "c1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "c2"}));
    }

    TEST_F(StreamTest, SubscriptionTakenInACallbackIsNotCalledByThatDelivery)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (!m_new.has_value())
            {
                m_new = probe("n");
            }
        });

        m_stream.emit(1);
        EXPECT_EQ(take(), Log{"a1"});
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "n2"}));
    }

    TEST_F(StreamTest, DetachingTheLastOfADeliveryEndsIt)
    {
        m_a = probe("a");
        m_b = m_stream.subscribe([this](const int &value) {
            note("b", value);
            if (value == 1)
            {
                m_c->cancel();
                m_d = probe("d");
            }
        });
        m_c = probe("c");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "b2", "d2"}));
    }

    TEST_F(StreamTest, MoveDuringItsOwnCallback)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (!m_other.has_value())
            {
                m_other.emplace(std::move(*m_a));
            }
        });
        m_b = probe("b");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "b2"}));

        // The subscription is the one moved to now.
        m_a.reset();
        m_stream.emit(3);
        EXPECT_EQ(take(), (Log{"a3", "b3"}));
        m_other.reset();
        m_stream.emit(4);
        EXPECT_EQ(take(), Log{"b4"});
    }

    // The detach a cancel() leaves pending moves with the subscription: the delivery finishes
    // it on the one moved to, never on the holder moved from, which takes another here.
    TEST_F(StreamTest, CancelledThenMovedDuringItsOwnCallback)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_a->cancel();
            m_other.emplace(std::move(*m_a));
            m_a.reset();
            m_a.emplace(probe("n"));
        });
        m_b = probe("b");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "b1"}));
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"b2", "n2"}));

        m_a.reset();
        m_other.reset();
        m_stream.emit(3);
        EXPECT_EQ(take(), Log{"b3"});
    }

    TEST_F(StreamTest, NestedEmitOnAnEventStreamComesFirst)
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
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "c2", "b1", "c1"}));
    }

    TEST_F(StreamTest, NestedEmitWithDetachesInBothDeliveries)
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

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "b1"}));
    }

    TEST_F(StreamTest, NestedCancelOfTheOuterCurrentReturnsAtOnce)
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
                m_a->cancel();
            }
        });

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "b1"}));
        m_stream.emit(3);
        EXPECT_EQ(take(), Log{"b3"});

        m_a->cancel();
        m_stream.emit(4);
        EXPECT_EQ(take(), Log{"b4"});
    }

    // a, called for 1, emits 2; called again for 2, it cancels itself. Back in its call for 1,
    // the nested delivery over, it destroys its subscription and takes another in the same
    // holder: the outer delivery must not finish its detach on the new one.
    TEST_F(StreamTest, NestedSelfCancelThenOuterDestroys)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (value == 1)
            {
                m_stream.emit(2);
                m_a.reset();
                m_a.emplace(probe("n"));
            }
            else
            {
                m_a->cancel();
            }
        });
        m_b = probe("b");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "b1"}));
        m_stream.emit(3);
        EXPECT_EQ(take(), (Log{"b3", "n3"}));

        m_a.reset();
        m_stream.emit(4);
        EXPECT_EQ(take(), Log{"b4"});
    }

    // The same, the holder rebound by a move assignment.
    TEST_F(StreamTest, NestedSelfCancelThenOuterRebinds)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (value == 1)
            {
                m_stream.emit(2);
                m_a = probe("n");
            }
            else
            {
                m_a->cancel();
            }
        });
        m_b = probe("b");

        m_stream.emit(1);
        EXPECT_EQ(take(), (Log{"a1", "a2", "b2", "b1"}));
        m_stream.emit(3);
        EXPECT_EQ(take(), (Log{"b3", "n3"}));

        m_a.reset();
        m_stream.emit(4);
        EXPECT_EQ(take(), Log{"b4"});
    }

    TEST_F(StreamTest, StreamDestroyedBeforeItsSubscriptionsLeavesThemEmpty)
    {
        std::optional<Stream<int>> stream(std::in_place);
        const Probe probeA{.log = &m_log, .name = "a"};
        const auto record = [&probeA](const int &value) {
            probeA.log->push_back(probeA.name + std::to_string(value));
        };
        m_a = stream->subscribe(record);
        m_b = stream->subscribe(record);
        m_c = stream->subscribe(record);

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

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only from EXPECT_THROW
    TEST_F(StreamTest, CallbackThatThrowsLeavesTheStreamUsable)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            m_a->cancel();
            if (value == 1)
            {
                throw std::runtime_error("a callback that throws");
            }
        });
        m_b = probe("b");

        EXPECT_THROW(m_stream.emit(1), std::runtime_error);
        EXPECT_EQ(take(), Log{"a1"});
        m_stream.emit(2);
        EXPECT_EQ(take(), Log{"b2"});

        m_a->cancel();
        m_stream.emit(3);
        EXPECT_EQ(take(), Log{"b3"});
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only from EXPECT_THROW
    TEST_F(StreamTest, CallbackThatThrowsWithoutDetachingLeavesTheStreamUsable)
    {
        m_a = m_stream.subscribe([this](const int &value) {
            note("a", value);
            if (value == 1)
            {
                throw std::runtime_error("a callback that throws");
            }
        });
        m_b = probe("b");

        EXPECT_THROW(m_stream.emit(1), std::runtime_error);
        EXPECT_EQ(take(), Log{"a1"});
        m_stream.emit(2);
        EXPECT_EQ(take(), (Log{"a2", "b2"}));
    }

    TEST_F(StreamTest, SubscriptionIsFourWords)
    {
        static_assert(sizeof(StreamSubscription<int>) == 4 * sizeof(void *));
    }

} // namespace
} // namespace act::stream
