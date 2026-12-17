// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_active_object_freertos.cpp
 * @brief Unit tests of ActiveObject under FreeRTOS only: posts in an interrupt and before the
 *        scheduler starts, refusals that wake nobody, and the copy of a message.
 */

#include "act_ao/active_object.hpp"
#include "act_os/thread.hpp"

#include "before_scheduler.hpp"
#include "fake_interrupt.hpp"
#include "recorder.hpp"
#include "test_threads.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <vector>

#include <gtest/gtest.h>
#include <signal.h> // NOLINT(modernize-deprecated-headers,hicpp-deprecated-headers): of POSIX

namespace act::ao
{
namespace
{

    constexpr UBaseType_t URGENT_PRIORITY = 4;

    /** @brief An object posted to, then started, before the scheduler */
    struct Early
    {
        ActiveObject<int, 4> object;
        Recorder recorder;
        std::array<bool, 3> areAccepted{};
    };

    // Never destroyed: the other tests do not stop it, and there is no scheduler after main
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory,cppcoreguidelines-avoid-non-const-global-variables)
    Early &EARLY = *new Early;

    /** @brief Get the config of an object more urgent than the tests */
    os::ThreadConfig UrgentConfig()
    {
        os::ThreadConfig config = os::TestConfig();
        config.priority = URGENT_PRIORITY;
        return config;
    }

    TEST(ActiveObjectFreertosTest, PostedBeforeTheScheduler)
    {
        EXPECT_TRUE(EARLY.object.postEvent(4));
        EARLY.object.stop();

        EXPECT_EQ(EARLY.areAccepted, (std::array{true, true, true}));
        EXPECT_EQ(EARLY.recorder.log(), (std::vector{ON_START, 1, 2, 3, 4}));
    }

    TEST(ActiveObjectFreertosTest, FromAnInterrupt)
    {
        ActiveObject<int, 4> object;
        Recorder recorder;
        object.start(recorder, UrgentConfig());
        EXPECT_EQ(recorder.log(), (std::vector{ON_START}));

        bool isAccepted = false;
        os::RunAsInterrupt([&object, &isAccepted]() { isAccepted = object.postEvent(1); });

        EXPECT_TRUE(isAccepted);
        // The object is more urgent: it has run already
        EXPECT_EQ(recorder.log(), (std::vector{ON_START, 1}));
    }

    TEST(ActiveObjectFreertosTest, FromAnInterruptWhenFull)
    {
        ActiveObject<int, 2> object;
        Holder holder;
        object.start(holder, os::TestConfig());
        EXPECT_TRUE(object.postEvent(1));
        holder.waitUntilHeld();
        EXPECT_TRUE(object.postEvent(2));

        bool isAccepted = true;
        unsigned refusedNb = 0;
        os::RunAsInterrupt([&object, &isAccepted, &refusedNb]() {
            isAccepted = object.postEvent(3);
            refusedNb = object.refusedCount();
        });
        holder.release();
        object.stop();

        EXPECT_FALSE(isAccepted);
        EXPECT_EQ(refusedNb, 1);
        EXPECT_EQ(holder.handledNb(), 2);
    }

    TEST(ActiveObjectFreertosTest, RefusalDoesNotWake)
    {
        ActiveObject<int, 2> object;
        Holder holder;
        object.start(holder, os::TestConfig());
        EXPECT_TRUE(object.postEvent(1));
        holder.waitUntilHeld();

        // A notification suspends the scheduler, and nothing else does it here
        const int before = schedulerSuspensionsNb;
        const bool isSecondAccepted = object.postEvent(2);
        const int afterAccepted = schedulerSuspensionsNb;
        const bool isThirdAccepted = object.postEvent(3);
        const int afterRefused = schedulerSuspensionsNb;
        holder.release();
        object.stop();

        EXPECT_TRUE(isSecondAccepted);
        EXPECT_FALSE(isThirdAccepted);
        EXPECT_EQ(afterAccepted, before + 1);
        EXPECT_EQ(afterRefused, afterAccepted);
    }

    /** @brief What happens to the messages of a test */
    struct Counts
    {
        int copiesNb = 0;
        int maskedCopiesNb = 0;
        int movesNb = 0;
        int maskedMovesNb = 0;

        bool operator==(const Counts &) const = default;
    };

    /** @brief Get 1 if the interrupts are masked, 0 otherwise */
    int IsMasked()
    {
        // The tick is a signal of the POSIX port, which a critical section blocks
        sigset_t blocked;
        pthread_sigmask(SIG_BLOCK, nullptr, &blocked);
        return sigismember(&blocked, SIGALRM);
    }

    /** @brief A message with a copy and a move of its own, which are counted */
    struct CountedMessage
    {
        explicit CountedMessage(Counts &of)
            : counts(&of)
        {
        }

        CountedMessage(const CountedMessage &other)
            : counts(other.counts)
        {
            ++counts->copiesNb;
            counts->maskedCopiesNb += IsMasked();
        }

        CountedMessage(CountedMessage &&other) noexcept
            : counts(other.counts)
        {
            ++counts->movesNb;
            counts->maskedMovesNb += IsMasked();
        }

        CountedMessage &operator=(const CountedMessage &) = delete;
        CountedMessage &operator=(CountedMessage &&) = delete;
        ~CountedMessage() = default;

        Counts *counts;
    };

    TEST(ActiveObjectFreertosTest, MessageIsCopiedBeforeTheInterruptsAreMasked)
    {
        Counts counts;
        Counts countsOfInterrupt;
        int handledNb = 0;
        ActiveObject<CountedMessage, 4> object;
        object.start([&handledNb](const CountedMessage &) { ++handledNb; }, os::TestConfig());

        EXPECT_TRUE(object.postEvent(CountedMessage(counts)));
        os::RunAsInterrupt([&object, &countsOfInterrupt]() {
            (void)object.postEvent(CountedMessage(countsOfInterrupt));
        });
        object.stop();

        EXPECT_EQ(handledNb, 2);
        EXPECT_EQ(counts,
                  (Counts{.copiesNb = 1, .maskedCopiesNb = 0, .movesNb = 1, .maskedMovesNb = 1}));
        // All of an interrupt is masked
        EXPECT_EQ(countsOfInterrupt,
                  (Counts{.copiesNb = 1, .maskedCopiesNb = 1, .movesNb = 1, .maskedMovesNb = 1}));
    }

} // namespace
} // namespace act::ao

void act::os::UseBeforeTheScheduler()
{
    ao::Early &early = ao::EARLY;
    early.areAccepted.at(0) = early.object.postEvent(1);
    RunAsInterrupt([&early]() { early.areAccepted.at(1) = early.object.postEvent(2); });
    early.object.start(early.recorder, TestConfig(EARLY_STACK));
    early.areAccepted.at(2) = early.object.postEvent(3);
}
