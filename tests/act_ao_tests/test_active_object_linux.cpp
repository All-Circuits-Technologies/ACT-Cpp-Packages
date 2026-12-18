// SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_active_object_linux.cpp
 * @brief Unit tests of what only Linux allows to ActiveObject: messages that hold memory, posts by
 *        move, and no limit. Also its assertions, in the builds that keep assert().
 */

#include "act_ao/active_object.hpp"
#include "act_os/notification.hpp"

#include "recorder.hpp"
#include "test_threads.hpp"

#include <atomic>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace act::ao
{
namespace
{

    /** @brief The objects of a message, without a limit and with one */
    template <typename TMsg>
    struct Both
    {
        HeapActiveObject<TMsg> unlimited;
        ActiveObject<TMsg, 4> limited;
    };

    /** @brief A message that counts its copies, and not its moves */
    class CountedMessage
    {
      public:
        explicit CountedMessage(int &copiesNb)
            : m_copiesNb(&copiesNb)
        {
        }

        CountedMessage(const CountedMessage &other)
            : m_copiesNb(other.m_copiesNb)
        {
            ++*m_copiesNb;
        }

        CountedMessage(CountedMessage &&) noexcept = default;
        CountedMessage &operator=(const CountedMessage &) = delete;
        CountedMessage &operator=(CountedMessage &&) = delete;
        ~CountedMessage() = default;

      private:
        int *m_copiesNb;
    };

    /** @brief A message that posts an empty one when its last copy is destroyed */
    template <template <typename> typename TObject>
    class PostingMessage
    {
      public:
        using Object = TObject<PostingMessage>;

        /** @brief Create an empty message, which posts nothing */
        PostingMessage() = default;

        /** @brief Create a message that tells if its post is accepted */
        PostingMessage(Object &object, bool &isAccepted)
            : m_last(&object, [&isAccepted](Object *target) {
                  isAccepted = target->postEvent(PostingMessage());
              })
        {
        }

      private:
        std::shared_ptr<Object> m_last;
    };

    /** @brief A message whose copy posts an empty one to the same object */
    template <template <typename> typename TObject>
    class MessageWithPostingCopy
    {
      public:
        using Object = TObject<MessageWithPostingCopy>;

        /** @brief Create an empty message, which posts nothing */
        MessageWithPostingCopy() = default;

        explicit MessageWithPostingCopy(Object &object)
            : m_object(&object)
        {
        }

        MessageWithPostingCopy(const MessageWithPostingCopy &other)
        {
            if (other.m_object != nullptr)
            {
                (void)other.m_object->postEvent(MessageWithPostingCopy());
            }
        }

        MessageWithPostingCopy(MessageWithPostingCopy &&) noexcept = default;
        MessageWithPostingCopy &operator=(const MessageWithPostingCopy &) = delete;
        MessageWithPostingCopy &operator=(MessageWithPostingCopy &&) = delete;
        ~MessageWithPostingCopy() = default;

      private:
        Object *m_object = nullptr;
    };

    template <typename TMsg>
    using Unlimited = HeapActiveObject<TMsg>;

    template <typename TMsg>
    using Limited = ActiveObject<TMsg, 4>;

    /** @brief Post short and long texts, by copy and by move */
    template <typename TObject>
    void CheckStrings(TObject &object)
    {
        constexpr std::size_t longSize = 1000;
        const std::string longText(longSize, 'a');
        std::vector<std::string> received;
        object.start([&received](const std::string &msg) { received.push_back(msg); });

        EXPECT_TRUE(object.postEvent("short"));
        EXPECT_TRUE(object.postEvent(longText));
        EXPECT_TRUE(object.postEvent(std::string(longText)));
        object.stop();

        EXPECT_EQ(received, (std::vector<std::string>{"short", longText, longText}));
    }

    TEST(ActiveObjectLinuxTest, TakesAString)
    {
        Both<std::string> objects;

        CheckStrings(objects.unlimited);
        CheckStrings(objects.limited);
    }

    /** @brief Post a message by move, then by copy */
    template <typename TObject>
    void CheckCopies(TObject &object)
    {
        int copiesNb = 0;
        object.start([](const CountedMessage &) {});

        EXPECT_TRUE(object.postEvent(CountedMessage(copiesNb)));
        EXPECT_EQ(copiesNb, 0);

        const CountedMessage kept(copiesNb);
        EXPECT_TRUE(object.postEvent(kept));
        object.stop();
        EXPECT_EQ(copiesNb, 1);
    }

    TEST(ActiveObjectLinuxTest, MovedMessageIsNotCopied)
    {
        Both<CountedMessage> objects;

        CheckCopies(objects.unlimited);
        CheckCopies(objects.limited);
    }

    /** @brief Post a message by copy, which posts another one */
    template <template <typename> typename TObject>
    void CheckPostWhenCopied()
    {
        using Message = MessageWithPostingCopy<TObject>;
        int handledNb = 0;
        typename Message::Object object;
        object.start([&handledNb](const Message &) { ++handledNb; });

        const Message message(object);
        EXPECT_TRUE(object.postEvent(message));
        object.stop();

        EXPECT_EQ(handledNb, 2);
    }

    TEST(ActiveObjectLinuxTest, MessageThatPostsWhenCopied)
    {
        CheckPostWhenCopied<Unlimited>();
        CheckPostWhenCopied<Limited>();
    }

    /** @brief Handle a message that posts another one when it is destroyed */
    template <template <typename> typename TObject>
    void CheckPostWhenDestroyed()
    {
        using Message = PostingMessage<TObject>;
        bool isAccepted = false;
        std::atomic<int> handledNb = 0;
        typename Message::Object object;
        object.start([&handledNb](const Message &) { ++handledNb; });

        EXPECT_TRUE(object.postEvent(Message(object, isAccepted)));
        object.stop();

        EXPECT_TRUE(isAccepted);
        EXPECT_EQ(handledNb, 2);
        EXPECT_EQ(object.refusedCount(), 0);
    }

    /** @brief Refuse a message, which is then destroyed in the post: the one it posts is refused
     * too */
    template <template <typename> typename TObject>
    void CheckPostWhenRefused()
    {
        using Message = PostingMessage<TObject>;
        bool isAccepted = true;
        typename Message::Object object;
        object.start([](const Message &) {});
        object.stop();

        EXPECT_FALSE(object.postEvent(Message(object, isAccepted)));
        EXPECT_FALSE(isAccepted);
        EXPECT_EQ(object.refusedCount(), 2);
    }

    TEST(ActiveObjectLinuxTest, MessageThatPostsWhenDestroyed)
    {
        CheckPostWhenDestroyed<Unlimited>();
        CheckPostWhenDestroyed<Limited>();
    }

    TEST(ActiveObjectLinuxTest, MessageThatPostsWhenRefused)
    {
        CheckPostWhenRefused<Unlimited>();
        CheckPostWhenRefused<Limited>();
    }

    /** @brief Destroy an object with a message that then posts to it */
    template <template <typename> typename TObject>
    void CheckPostWhenItsObjectIsDestroyed()
    {
        bool isAccepted = true;
        {
            typename PostingMessage<TObject>::Object object;
            EXPECT_TRUE(object.postEvent(PostingMessage<TObject>(object, isAccepted)));
        }
        EXPECT_FALSE(isAccepted);
    }

    TEST(ActiveObjectLinuxTest, MessageThatPostsWhenItsObjectIsDestroyed)
    {
        CheckPostWhenItsObjectIsDestroyed<Unlimited>();
        CheckPostWhenItsObjectIsDestroyed<Limited>();
    }

    TEST(ActiveObjectLinuxTest, HasNoLimit)
    {
        constexpr int messagesNb = 100000;
        HeapActiveObject<int> object;
        Holder holder;
        object.start(holder);
        EXPECT_TRUE(object.postEvent(0));
        holder.waitUntilHeld();

        int acceptedNb = 1;
        for (int msg = 1; msg < messagesNb; ++msg)
        {
            acceptedNb += object.postEvent(msg) ? 1 : 0;
        }
        holder.release();
        object.stop();

        EXPECT_EQ(acceptedNb, messagesNb);
        EXPECT_EQ(holder.handledNb(), messagesNb);
    }

#ifndef NDEBUG

    // NOLINTBEGIN(readability-function-cognitive-complexity): only from EXPECT_DEATH
    TEST(ActiveObjectDeathTest, StartedTwiceAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                HeapActiveObject<int> object;
                object.start([](const int &) {});
                object.start([](const int &) {});
            },
            "is joined before it starts again");
    }

    TEST(ActiveObjectDeathTest, StoppedByItsHandlerAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                HeapActiveObject<int> object;
                object.start([&object](const int &) { object.stop(); });
                (void)object.postEvent(1);
                object.stop();
            },
            "does not join itself");
    }

    TEST(ActiveObjectDeathTest, StoppedByTwoThreadsAsserts)
    {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_DEATH(
            {
                os::Notification never;
                HeapActiveObject<int> object;
                object.start([&never](const int &) { never.wait(); });
                (void)object.postEvent(1);
                const os::TestThread other([&object]() { object.stop(); });
                object.stop();
            },
            "one thread at a time joins a thread");
    }
    // NOLINTEND(readability-function-cognitive-complexity)

#endif

} // namespace
} // namespace act::ao
