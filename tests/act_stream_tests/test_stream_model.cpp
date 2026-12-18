// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_stream_model.cpp
 * @brief Random programs of subscribes, detaches, moves and emissions, run from the callbacks,
 *        on an event stream or a state stream and on a reference model: both logs are the same, and
 *        so are the values a state stream holds.
 */

#include "act_stream/state_stream.hpp"
#include "act_stream/stream.hpp"
#include "act_stream/stream_subscription.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace act::stream
{
namespace
{

    /** @brief The holders a program uses */
    constexpr std::size_t HOLDERS = 8;

    /** @brief The emissions a program may nest */
    constexpr int DEPTH_MAX = 3;

    /** @brief The operations a program runs at its top level */
    constexpr int OPERATIONS = 50;

    /** @brief The seeds tried */
    constexpr std::uint32_t SEEDS = 500;

    /** @brief The value of a state stream before any emission, never emitted */
    constexpr int INITIAL = -1;

    /** @brief One call: the subscription's identifier and the value */
    using Call = std::pair<int, int>;

    /** @brief What a program does at one step */
    enum class Op : std::uint8_t
    {
        /** @brief Subscribe into holder k */
        SUBSCRIBE,

        /** @brief cancel() of holder k */
        CANCEL,

        /** @brief Destroy what holder k holds */
        RESET,

        /** @brief Move-assign holder k into holder j */
        MOVE_ASSIGN,

        /** @brief Move-construct holder k into the first holder that holds nothing */
        MOVE_CONSTRUCT,

        /** @brief Emit, while the nesting allows it */
        EMIT,

        /** @brief Nothing */
        NOTHING,
    };

    /**
     * @brief The steps drawn, each as often as it appears: subscribes and emissions three
     *        times as often as the others, so that a program has callbacks to run.
     */
    constexpr std::array<Op, 12> OPS{Op::SUBSCRIBE,
                                     Op::SUBSCRIBE,
                                     Op::SUBSCRIBE,
                                     Op::CANCEL,
                                     Op::RESET,
                                     Op::MOVE_ASSIGN,
                                     Op::MOVE_CONSTRUCT,
                                     Op::EMIT,
                                     Op::EMIT,
                                     Op::EMIT,
                                     Op::NOTHING,
                                     Op::NOTHING};

    /** @brief One step of a program */
    struct Action
    {
        /** @brief What it does */
        Op op;

        /** @brief The holder it acts on */
        std::size_t k;

        /** @brief The other holder of a move assignment, never k */
        std::size_t j;

        /** @brief In a callback, whether k is the holder of the subscription called */
        bool own;
    };

    /**
     * @brief Draws one step
     * @param random The generator
     * @return The step
     */
    Action draw(std::mt19937 &random)
    {
        const Op op = OPS.at(random() % OPS.size());
        const std::size_t k = random() % HOLDERS;
        const std::size_t j = (k + 1 + (random() % (HOLDERS - 1))) % HOLDERS;
        const bool own = (random() % 2) == 0;
        return Action{.op = op, .k = k, .j = j, .own = own};
    }

    /** @brief What a holder holds, as the program sees it */
    struct Holder
    {
        /** @brief Whether the std::optional holds an object */
        bool engaged = false;

        /** @brief The subscription attached through it, or -1 */
        int id = -1;
    };

    /**
     * @brief A program run on a world: the stream or its model. The two run the same steps
     *        from the same seed, at the same moments, as long as they behave the same.
     */
    class Program
    {
      public:
        Program(const Program &) = delete;
        Program &operator=(const Program &) = delete;
        Program(Program &&) = delete;
        Program &operator=(Program &&) = delete;

        /**
         * @brief Runs the program of a seed
         * @param seed The seed
         */
        void run(std::uint32_t seed)
        {
            m_random.seed(seed);
            for (int operation = 0; operation < OPERATIONS; ++operation)
            {
                perform(draw(m_random));
                m_values.push_back(current());
            }
        }

        /**
         * @brief The calls seen, in order
         * @return The log
         */
        [[nodiscard]] const std::vector<Call> &log() const
        {
            return m_log;
        }

        /**
         * @brief The value held after each operation of the top level
         * @return The values, none for an event stream
         */
        [[nodiscard]] const std::vector<std::optional<int>> &values() const
        {
            return m_values;
        }

      protected:
        // NOLINTNEXTLINE(cert-msc32-c,cert-msc51-cpp): run() gives the seed
        Program() = default;
        ~Program() = default;

        /**
         * @brief A callback is called: logs it, then takes at most one step, half the time on
         *        its own holder. After a nested emission, it takes one more, which emits nothing.
         * @param id The subscription called
         * @param value The value
         */
        void call(int id, int value)
        {
            m_log.emplace_back(id, value);
            const bool emitted = perform(ownHolder(draw(m_random), id));
            if (emitted)
            {
                const Action after = ownHolder(draw(m_random), id);
                if (after.op != Op::EMIT)
                {
                    perform(after);
                }
            }
        }

        /**
         * @brief What a holder holds, before the step that changes it
         * @param k The holder
         * @return Its state
         */
        [[nodiscard]] const Holder &holder(std::size_t k) const
        {
            return m_holders.at(k);
        }

        /** @brief Subscribes a new subscription into a holder */
        virtual void subscribe(std::size_t k, int id) = 0;
        /** @brief cancel() of a holder */
        virtual void cancel(std::size_t k) = 0;
        /** @brief Destroys what a holder holds */
        virtual void reset(std::size_t k) = 0;
        /** @brief Move-assigns a holder into another, as std::optional does */
        virtual void moveAssign(std::size_t k, std::size_t j) = 0;
        /** @brief Move-constructs what a holder holds into a holder that holds nothing */
        virtual void moveConstruct(std::size_t k, std::size_t j) = 0;
        /** @brief Emits a value */
        virtual void emit(int value) = 0;
        /**
         * @brief The value held now
         * @return The value, none for an event stream
         */
        [[nodiscard]] virtual std::optional<int> current() const = 0;

      private:
        /**
         * @brief Points a step at the holder of the subscription called, if asked and if any
         * @param action The step
         * @param id The subscription called
         * @return The step
         */
        [[nodiscard]] Action ownHolder(Action action, int id) const
        {
            if (!action.own)
            {
                return action;
            }
            for (std::size_t k = 0; k < HOLDERS; ++k)
            {
                if (m_holders.at(k).id == id)
                {
                    action.k = k;
                    action.j = (k + 1 + action.j) % HOLDERS;
                    if (action.j == k)
                    {
                        action.j = (k + 1) % HOLDERS;
                    }
                }
            }
            return action;
        }

        /**
         * @brief Takes one step on the world, then on the holders
         * @param action The step
         * @return Whether it emitted
         */
        bool perform(const Action &action)
        {
            Holder &k = m_holders.at(action.k);
            Holder &j = m_holders.at(action.j);
            switch (action.op)
            {
                case Op::SUBSCRIBE:
                {
                    const int id = m_nextId++;
                    subscribe(action.k, id);
                    k = Holder{.engaged = true, .id = id};
                    return false;
                }
                case Op::CANCEL:
                    cancel(action.k);
                    k.id = -1;
                    return false;
                case Op::RESET:
                    reset(action.k);
                    k = Holder{};
                    return false;
                case Op::MOVE_ASSIGN:
                    moveAssign(action.k, action.j);
                    j = k;
                    k.id = -1;
                    return false;
                case Op::MOVE_CONSTRUCT:
                    for (std::size_t free = 0; free < HOLDERS; ++free)
                    {
                        if (k.engaged && !m_holders.at(free).engaged)
                        {
                            moveConstruct(action.k, free);
                            m_holders.at(free) = k;
                            k.id = -1;
                            break;
                        }
                    }
                    return false;
                case Op::EMIT:
                    if (m_depth >= DEPTH_MAX)
                    {
                        return false;
                    }
                    ++m_depth;
                    emit(m_nextValue++);
                    --m_depth;
                    return true;
                case Op::NOTHING:
                    return false;
            }
            return false;
        }

        /** @brief The steps */
        std::mt19937 m_random;

        /** @brief The calls seen */
        std::vector<Call> m_log;

        /** @brief The values held, operation by operation */
        std::vector<std::optional<int>> m_values;

        /** @brief What each holder holds */
        std::array<Holder, HOLDERS> m_holders;

        /** @brief The identifier of the next subscription */
        int m_nextId = 0;

        /** @brief The next value emitted */
        int m_nextValue = 0;

        /** @brief The emissions in progress */
        int m_depth = 0;
    };

    /** @brief The program on a stream and std::optional holders */
    template <typename TStream>
    class StreamProgram final : public Program
    {
      public:
        /**
         * @brief Constructs the stream
         * @param args What its constructor takes
         */
        template <typename... TArgs>
        explicit StreamProgram(const TArgs &...args)
            : m_stream(args...)
        {
        }

        ~StreamProgram() = default;
        StreamProgram(const StreamProgram &) = delete;
        StreamProgram &operator=(const StreamProgram &) = delete;
        StreamProgram(StreamProgram &&) = delete;
        StreamProgram &operator=(StreamProgram &&) = delete;

      private:
        /** @brief What a callback captures: one pointer to it */
        struct Record
        {
            /** @brief The program */
            StreamProgram *program;

            /** @brief The subscription's identifier */
            int id;
        };

        void subscribe(std::size_t k, int id) override
        {
            const Record *record = &m_records.emplace_back(Record{.program = this, .id = id});
            m_holders.at(k) = m_stream.subscribe(
                [record](const int &value) { record->program->call(record->id, value); });
        }

        void cancel(std::size_t k) override
        {
            if (auto &holder = m_holders.at(k); holder.has_value())
            {
                holder->cancel();
            }
        }

        void reset(std::size_t k) override
        {
            m_holders.at(k).reset();
        }

        void moveAssign(std::size_t k, std::size_t j) override
        {
            m_holders.at(j) = std::move(m_holders.at(k));
        }

        void moveConstruct(std::size_t k, std::size_t j) override
        {
            // NOLINTNEXTLINE(bugprone-unchecked-optional-access): perform() checks it
            m_holders.at(j).emplace(std::move(*m_holders.at(k)));
        }

        void emit(int value) override
        {
            m_stream.emit(value);
        }

        [[nodiscard]] std::optional<int> current() const override
        {
            if constexpr (requires { m_stream.value(); })
            {
                return m_stream.value();
            }
            else
            {
                return std::nullopt;
            }
        }

        /** @brief The stream */
        TStream m_stream;

        /** @brief At stable addresses */
        std::deque<Record> m_records;

        /** @brief The holders */
        std::array<std::optional<StreamSubscription<int>>, HOLDERS> m_holders;
    };

    /**
     * @brief The reference: the subscriptions attached, in order. An emission calls those
     *        present at its start, each if still attached at its turn; a nested one is a recursive
     *        call. For a state stream, an emission holds its value from its start, and ends after a
     *        call during which another emission started.
     */
    class ModelProgram final : public Program
    {
      public:
        /**
         * @brief Constructs the model of an event stream or of a state stream
         * @param state Whether it models a state stream
         */
        explicit ModelProgram(bool state)
            : m_state(state)
        {
        }

        ~ModelProgram() = default;
        ModelProgram(const ModelProgram &) = delete;
        ModelProgram &operator=(const ModelProgram &) = delete;
        ModelProgram(ModelProgram &&) = delete;
        ModelProgram &operator=(ModelProgram &&) = delete;

      private:
        /**
         * @brief Detaches the subscription attached through a holder, if any
         * @param k The holder
         */
        void detach(std::size_t k)
        {
            std::erase(m_order, holder(k).id);
        }

        void subscribe(std::size_t k, int id) override
        {
            m_order.push_back(id);
            detach(k);
        }

        void cancel(std::size_t k) override
        {
            detach(k);
        }

        void reset(std::size_t k) override
        {
            detach(k);
        }

        void moveAssign(std::size_t k, std::size_t j) override
        {
            (void)k;
            detach(j);
        }

        void moveConstruct(std::size_t k, std::size_t j) override
        {
            (void)k;
            (void)j;
        }

        void emit(int value) override
        {
            const int emission = ++m_emissions;
            m_value = value;
            const std::vector<int> present = m_order;
            for (const int id : present)
            {
                if (std::ranges::find(m_order, id) != m_order.end())
                {
                    call(id, value);
                }
                if (m_state && (m_emissions != emission))
                {
                    break;
                }
            }
        }

        [[nodiscard]] std::optional<int> current() const override
        {
            if (m_state)
            {
                return m_value;
            }
            return std::nullopt;
        }

        /** @brief Whether it models a state stream */
        bool m_state;

        /** @brief The subscriptions attached, in order */
        std::vector<int> m_order;

        /** @brief The emissions started */
        int m_emissions = 0;

        /** @brief The value of the last emission started */
        int m_value = INITIAL;
    };

    TEST(StreamModelTest, RandomProgramsMatchTheModel)
    {
        for (std::uint32_t seed = 1; seed <= SEEDS; ++seed)
        {
            StreamProgram<Stream<int>> stream;
            ModelProgram model(false);
            stream.run(seed);
            model.run(seed);
            ASSERT_EQ(stream.log(), model.log()) << "seed " << seed;
        }
    }

    TEST(StateStreamModelTest, RandomProgramsMatchTheModel)
    {
        for (std::uint32_t seed = 1; seed <= SEEDS; ++seed)
        {
            StreamProgram<StateStream<int>> stream(INITIAL);
            ModelProgram model(true);
            stream.run(seed);
            model.run(seed);
            ASSERT_EQ(stream.log(), model.log()) << "seed " << seed;
            ASSERT_EQ(stream.values(), model.values()) << "seed " << seed;
        }
    }

} // namespace
} // namespace act::stream
