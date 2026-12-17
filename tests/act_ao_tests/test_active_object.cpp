// SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_active_object.cpp
 * @brief Unit tests of ActiveObject that every port must pass: the order of the messages, the
 * thread that handles them, the stop, and the posts that race with it. Each program gives
 *        tested_object.hpp, for objects with a capacity or without a limit.
 */

#include "act_ao/abs_active_object.hpp"
#include "act_ao/abs_active_object_handler.hpp"

#include "recorder.hpp"
#include "test_threads.hpp"
#include "tested_object.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

namespace act::ao
{
namespace
{

    TEST(ActiveObjectTest, PostedBeforeStartComesAfterOnStart)
    {
        TestedObject<int, 4> object;
        Recorder recorder;

        EXPECT_TRUE(object.postEvent(1));
        EXPECT_TRUE(object.postEvent(2));
        EXPECT_TRUE(object.postEvent(3));
        object.start(recorder, os::TestConfig());
        object.stop();

        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1, 2, 3}));
        EXPECT_EQ(object.refusedCount(), 0);
    }

    TEST(ActiveObjectTest, HandlesInItsOwnThread)
    {
        struct Handler final : AbsActiveObjectHandler<int>
        {
            void onStart() override
            {
                startThread = std::this_thread::get_id();
            }

            void handle(const int & /*msg*/) override
            {
                handleThread = std::this_thread::get_id();
            }

            std::thread::id startThread;
            std::thread::id handleThread;
        } handler;
        TestedObject<int, 4> object;

        object.start(handler, os::TestConfig());
        EXPECT_TRUE(object.postEvent(1));
        object.stop();

        EXPECT_NE(handler.handleThread, std::thread::id());
        EXPECT_NE(handler.handleThread, std::this_thread::get_id());
        EXPECT_EQ(handler.handleThread, handler.startThread);
    }

    TEST(ActiveObjectTest, TakesALambda)
    {
        class Owner
        {
          public:
            void run()
            {
                m_object.start([this](const int &msg) { m_sum += msg; }, os::TestConfig());
                EXPECT_TRUE(m_object.postEvent(1));
                EXPECT_TRUE(m_object.postEvent(2));
                m_object.stop();
            }

            [[nodiscard]] int sum() const
            {
                return m_sum;
            }

          private:
            TestedObject<int, 4> m_object;
            int m_sum = 0;
        };
        Owner owner;

        owner.run();

        EXPECT_EQ(owner.sum(), 3);
    }

    TEST(ActiveObjectTest, LosesNothingFromSeveralThreads)
    {
        static constexpr int POSTERS_NB = 4;
        static constexpr int POSTS_NB = 2000;
        struct Message
        {
            int poster = 0;
            int rank = 0;
        };
        struct State
        {
            std::array<int, POSTERS_NB> handledNb{};
            bool isOrdered = true;
            std::atomic<int> postersNb = 0;
        } state;
        TestedObject<Message, 16> object;
        object.start(
            [&state](const Message &msg) {
                int &handledNb = state.handledNb.at(msg.poster);
                state.isOrdered = state.isOrdered && msg.rank == handledNb;
                ++handledNb;
            },
            os::TestConfig());

        os::RunInThreads(POSTERS_NB, [&state, &object]() {
            const int poster = state.postersNb++;
            for (int rank = 0; rank < POSTS_NB; ++rank)
            {
                while (!object.postEvent({.poster = poster, .rank = rank}))
                {
                    os::SleepMs(0);
                }
            }
        });
        object.stop();

        EXPECT_TRUE(state.isOrdered);
        EXPECT_EQ(state.handledNb, (std::array{POSTS_NB, POSTS_NB, POSTS_NB, POSTS_NB}));
    }

    TEST(ActiveObjectTest, RefusesWhenFull)
    {
        constexpr bool isAcceptedWhenFull = !IS_LIMITED;
        TestedObject<int, 3> object;
        Holder holder;
        object.start(holder, os::TestConfig());

        EXPECT_TRUE(object.postEvent(1));
        holder.waitUntilHeld();
        EXPECT_TRUE(object.postEvent(2));
        EXPECT_TRUE(object.postEvent(3));
        EXPECT_EQ(object.postEvent(4), isAcceptedWhenFull);
        EXPECT_EQ(object.refusedCount(), isAcceptedWhenFull ? 0 : 1);
        holder.release();
        object.stop();

        EXPECT_EQ(holder.handledNb(), isAcceptedWhenFull ? 4 : 3);
    }

    TEST(ActiveObjectTest, StopHandlesWhatIsLeft)
    {
        constexpr int messagesNb = 10;
        TestedObject<int, messagesNb> object;
        Holder holder;
        object.start(holder, os::TestConfig());
        for (int msg = 0; msg < messagesNb; ++msg)
        {
            EXPECT_TRUE(object.postEvent(msg));
        }

        // Nothing is handled before
        holder.waitUntilHeld();
        holder.release();
        object.stop();

        EXPECT_EQ(holder.handledNb(), messagesNb);
    }

    TEST(ActiveObjectTest, PostDuringStopIsHandled)
    {
        constexpr int stopFirstMs = 20;
        struct State
        {
            TestedObject<int, 4> object;
            int lastMsg = 0;
            bool isAccepted = false;
        } state;
        state.object.start(
            [&state](const int &msg) {
                state.lastMsg = msg;
                if (msg == 1)
                {
                    os::SleepMs(stopFirstMs);
                    state.isAccepted = state.object.postEvent(2);
                }
            },
            os::TestConfig());

        EXPECT_TRUE(state.object.postEvent(1));
        state.object.stop();

        EXPECT_TRUE(state.isAccepted);
        EXPECT_EQ(state.lastMsg, 2);
        EXPECT_EQ(state.object.refusedCount(), 0);
    }

    TEST(ActiveObjectTest, PostAfterStopIsRefused)
    {
        TestedObject<int, 4> object;
        Recorder recorder;
        object.start(recorder, os::TestConfig());
        object.stop();

        EXPECT_FALSE(object.postEvent(1));
        EXPECT_EQ(object.refusedCount(), 1);

        // Accepted again once started, and the refused one never comes
        object.start(recorder, os::TestConfig());
        EXPECT_TRUE(object.postEvent(2));
        object.stop();
        EXPECT_EQ(recorder.log(), (std::vector{ON_START, ON_START, 2}));
    }

    TEST(ActiveObjectTest, PostRacingWithStop)
    {
        static constexpr int TIMES_NB = 500;
        // The poster follows the handler, so that a post often comes when the queue is empty
        static constexpr int MAX_AHEAD = 2;
        int lostNb = 0;

        for (int count = 0; count < TIMES_NB; ++count)
        {
            struct State
            {
                TestedObject<int, 4> object;
                std::atomic<int> acceptedNb = 0;
                std::atomic<int> handledNb = 0;
            } state;
            state.object.start([&state](const int & /*msg*/) { ++state.handledNb; },
                               os::TestConfig());
            {
                const os::TestThread poster([&state]() {
                    while (state.object.postEvent(1))
                    {
                        ++state.acceptedNb;
                        while (state.acceptedNb - state.handledNb > MAX_AHEAD)
                        {
                            os::SleepMs(0);
                        }
                    }
                });
                while (state.acceptedNb <= count % 4)
                {
                    os::SleepMs(0);
                }
                state.object.stop();
            }
            lostNb += state.acceptedNb - state.handledNb;
        }

        EXPECT_EQ(lostNb, 0);
    }

    /** @brief Threads that post to an object, stopped and started again meanwhile */
    class RestartedObject
    {
        /* ## Constants */
      public:
        static constexpr int POSTERS_NB = 4;

        /* ## Methods */
      public:
        /** @brief Body of each thread that posts. One of them does it in interrupts */
        void post()
        {
            const int poster = m_postersNb++;
            Counts &counts = m_counts.at(poster);
            Message msg{.poster = poster};
            int phase = -1;
            int leftNb = 0;
            while (!m_isOver)
            {
                // A few posts in each phase: more than the capacity for all the threads, but none
                // is without end, for the stop to return
                if (const int now = m_phase; now != phase)
                {
                    phase = now;
                    leftNb = POSTS_IN_A_PHASE;
                }
                if (leftNb == 0)
                {
                    os::SleepMs(0);
                    continue;
                }

                --leftNb;
                ++msg.rank;
                if (postOne(msg))
                {
                    ++counts.acceptedNb;
                }
                else if (phase % 2 == 1 && phase == m_phase)
                {
                    m_isRefusedWhenFull = true;
                }
            }
        }

        /** @brief Start and stop the object many times, then make the threads end */
        void restart(int timesNb)
        {
            // Odd, for the long ones to be urgent or not
            constexpr int longEvery = 7;
            for (int count = 0; count < timesNb; ++count)
            {
                m_object.start([this](const Message &msg) { handle(msg); },
                               os::TestConfig(0, count % 2 == 0));
                ++m_phase;
                if (count % longEvery == 0)
                {
                    os::SleepMs(1);
                }
                ++m_phase;
                m_object.stop();
            }
            m_isOver = true;
        }

        /** @brief Tell if each accepted message was handled. It is read once the threads are over
         */
        [[nodiscard]] bool isEachHandled() const
        {
            return std::ranges::all_of(m_counts, [](const Counts &counts) {
                return counts.acceptedNb > 0 && counts.acceptedNb == counts.handledNb;
            });
        }

        /** @brief Tell if those of each thread came in their order, and none twice */
        [[nodiscard]] bool isOrdered() const
        {
            return m_isOrdered;
        }

        /** @brief Tell if a message was refused while the object ran */
        [[nodiscard]] bool isRefusedWhenFull() const
        {
            return m_isRefusedWhenFull;
        }

        /* ## Types */
      private:
        struct Message
        {
            int poster = 0;
            int rank = 0;
        };

        /** @brief The messages of a thread */
        struct Counts
        {
            std::atomic<int> acceptedNb = 0;
            std::atomic<int> handledNb = 0;
            int lastRank = 0;
        };

        /* ## Methods */
      private:
        bool postOne(const Message &msg)
        {
            if (msg.poster != 0)
            {
                return m_object.postEvent(msg);
            }
            bool isAccepted = false;
            os::RunInInterrupt(
                [this, &msg, &isAccepted]() { isAccepted = m_object.postEvent(msg); });
            return isAccepted;
        }

        void handle(const Message &msg)
        {
            Counts &counts = m_counts.at(msg.poster);
            m_isOrdered = m_isOrdered && msg.rank > counts.lastRank;
            counts.lastRank = msg.rank;
            ++counts.handledNb;
        }

        /* ## Constants */
      private:
        static constexpr int POSTS_IN_A_PHASE = 3;
        static constexpr int CAPACITY = 3;

        /* ## Data members */
      private:
        TestedObject<Message, CAPACITY> m_object;
        std::array<Counts, POSTERS_NB> m_counts;
        std::atomic<int> m_postersNb = 0;
        std::atomic<bool> m_isOver = false;

        /** @brief Odd while the object runs and nobody stops it */
        std::atomic<int> m_phase = 0;
        std::atomic<bool> m_isRefusedWhenFull = false;
        bool m_isOrdered = true;
    };

    TEST(ActiveObjectTest, RestartsWhileOthersPost)
    {
        constexpr int timesNb = 1000;
        RestartedObject object;

        {
            const os::TestThread restarter([&object]() { object.restart(timesNb); });
            os::RunInThreads(RestartedObject::POSTERS_NB, [&object]() { object.post(); });
        }

        EXPECT_TRUE(object.isEachHandled());
        EXPECT_TRUE(object.isOrdered());
        EXPECT_EQ(object.isRefusedWhenFull(), IS_LIMITED);
    }

    TEST(ActiveObjectTest, StartsAgainWithAnotherHandler)
    {
        constexpr int timesNb = 200;
        TestedObject<int, 4> object;
        Recorder first;
        Recorder second;
        std::vector<int> firstExpected;
        std::vector<int> secondExpected;

        for (int count = 0; count < timesNb; ++count)
        {
            const bool isFirst = count % 2 == 0;
            object.start(isFirst ? first : second, os::TestConfig());
            EXPECT_TRUE(object.postEvent(count));
            object.stop();
            std::vector<int> &expected = isFirst ? firstExpected : secondExpected;
            expected.push_back(ON_START);
            expected.push_back(count);
        }

        EXPECT_EQ(first.log(), firstExpected);
        EXPECT_EQ(second.log(), secondExpected);
    }

    TEST(ActiveObjectTest, StopWithoutStartKeepsTheMessages)
    {
        TestedObject<int, 4> object;
        Recorder recorder;

        EXPECT_TRUE(object.postEvent(1));
        object.stop();
        EXPECT_TRUE(object.postEvent(2));
        object.start(recorder, os::TestConfig());
        object.stop();
        object.stop();

        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1, 2}));
    }

    TEST(ActiveObjectTest, DestructorStops)
    {
        Recorder recorder;

        {
            TestedObject<int, 4> object;
            object.start(recorder, os::TestConfig());
            EXPECT_TRUE(object.postEvent(1));
            EXPECT_TRUE(object.postEvent(2));
        }

        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1, 2}));
    }

    TEST(ActiveObjectTest, DestroyedWithoutAStart)
    {
        {
            TestedObject<int, 4> object;
            EXPECT_TRUE(object.postEvent(1));
            EXPECT_TRUE(object.postEvent(2));
        }
        SUCCEED();
    }

    TEST(ActiveObjectTest, PostsToAnotherObjectThroughTheInterface)
    {
        struct Forwarder final : AbsActiveObjectHandler<int>
        {
            explicit Forwarder(AbsActiveObject<int> &target)
                : next(target)
            {
            }

            void handle(const int &msg) override
            {
                isAccepted = next.postEvent(msg) && next.refusedCount() == 0;
            }

            AbsActiveObject<int> &next;
            bool isAccepted = false;
        };
        TestedObject<int, 4> first;
        TestedObject<int, 4> second;
        Forwarder forwarder(second);
        Recorder recorder;
        second.start(recorder, os::TestConfig(1));
        first.start(forwarder, os::TestConfig());

        EXPECT_TRUE(first.postEvent(1));
        first.stop();
        second.stop();

        EXPECT_TRUE(forwarder.isAccepted);
        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1}));
    }

} // namespace
} // namespace act::ao
