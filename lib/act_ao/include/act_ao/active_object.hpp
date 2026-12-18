// SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_ao/abs_active_object.hpp"
#include "act_ao/abs_active_object_handler.hpp"
#include "act_ao/detail/fixed_queue.hpp"
#include "act_ao/detail/unlimited_queue.hpp"
#include "act_foundation/pointer_callback.hpp"
#include "act_os/critical_section.hpp"
#include "act_os/notification.hpp"
#include "act_os/thread.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <type_traits>
#include <utility>

namespace act::ao
{

namespace detail
{
    /** @brief Capacity of a HeapActiveObject, whose queue has no limit */
    inline constexpr std::size_t UNLIMITED = std::numeric_limits<std::size_t>::max();
} // namespace detail

/**
 * @brief An object with its own thread, which handles the messages that the others post
 *
 * The messages are handled one at a time, in the order they were accepted, so what the handler owns
 * needs no lock.
 *
 * - A post never waits for the handler. It is accepted before start(), during stop(),
 *   and before the scheduler of the OS starts.
 * - It is refused when the queue is full, and from the end of stop() to the next start().
 * - The message being handled counts in the capacity.
 * - stop() returns once every accepted message is handled and the thread has ended. So what posts
 *   without end is stopped first. start() can then be called again.
 *
 * start(), stop() and the destructor are called by one thread at a time. Each postEvent() has
 * returned before the destruction: that its message is handled does not prove it.
 *
 * @note It cannot be used by the constructor of a global of another file, unlike the classes of
 *       act_os: it may not be built yet.
 *
 * @warning These are mistakes of the caller, each an assertion of act_os: start() on an object that
 *          runs, stop() from its handler or from two threads at once, stop() before the scheduler
 *          starts if it was started. Without assertions, each of them can block for ever.
 *
 * @tparam TMsg The type of the messages. One that is not trivially copyable also has a move, made
 *              under the critical section: short, without an allocation nor a post. On a port
 *              without allocation, a message holds no resource
 * @tparam CAPACITY The most messages it holds. They are then in the object: nothing is allocated.
 *                  HeapActiveObject is the one without a limit
 */
template <typename TMsg, std::size_t CAPACITY>
class ActiveObject final : public AbsActiveObject<TMsg>
{
    static_assert(CAPACITY > 0, "an active object holds one message at least");
    static_assert(CAPACITY != detail::UNLIMITED || os::CriticalSection::CAN_ALLOCATE,
                  "there is no allocation on this OS: use an ActiveObject<TMsg, 10>, with a "
                  "capacity, rather than a HeapActiveObject");
    static_assert(std::is_copy_constructible_v<TMsg>, "a message is copied when it is posted");
    static_assert(std::is_move_constructible_v<TMsg>,
                  "a message is moved into the queue: do not delete its move constructor");
    static_assert(
        std::is_trivially_destructible_v<TMsg> || os::CriticalSection::CAN_ALLOCATE,
        "a message holds no memory nor other resource on this OS: keep the data elsewhere "
        "and post a number, a pointer or a fixed array");

    /* ## Types */
  public:
    /**
     * @brief The os::ThreadConfig of the port
     *
     * It depends on TMsg, so that its default value is only built by a call that leaves the config
     * out. That call does not build on a port whose config has no default value.
     */
    using Config = std::conditional_t<std::is_void_v<TMsg>, void, os::ThreadConfig>;

    /* ## Constructors */
  public:
    /** @brief Create an object that does not run, and accepts posts */
    ActiveObject() = default;

    ActiveObject(const ActiveObject &) = delete;
    ActiveObject &operator=(const ActiveObject &) = delete;
    ActiveObject(ActiveObject &&) = delete;
    ActiveObject &operator=(ActiveObject &&) = delete;

    /**
     * @brief Call stop()
     *
     * The messages that wait in an object that does not run are lost.
     *
     * @warning Each postEvent() must have returned. After it has put its message in the queue, it
     *          still uses the object to wake the thread: the message can be handled, and stop()
     *          return, before that.
     */
    ~ActiveObject()
    {
        stop();
        {
            // A message may post when it is destroyed
            const std::lock_guard lock(m_section);
            m_isEnded = true;
        }
        m_queue.clear(m_section);
    }

    /* ## Methods */
  public:
    /**
     * @brief Start the thread, which calls onStart(), then handle() for each message
     * @param handler It must live until stop() returns
     * @param config What the thread of the OS needs, see os::Thread
     * @throws std::system_error On Linux only, if the OS refuses the thread. The object does not
     *         run, and keeps what is posted for the next start()
     */
    void start(AbsActiveObjectHandler<TMsg> &handler, const Config &config = {})
    {
        launch(&handler,
               Callback::Of([&handler](const TMsg &msg) { handler.handle(msg); }),
               config);
    }

    /**
     * @brief Start the thread, which calls a callback for each message
     * @param callback It holds one pointer at most, see foundation::OnePointerCallable. What it
     *                 points at must live until stop() returns
     * @param config What the thread of the OS needs, see os::Thread
     * @throws std::system_error On Linux only, as the other start()
     */
    template <typename TCallback>
        requires(!std::derived_from<std::remove_cvref_t<TCallback>, AbsActiveObjectHandler<TMsg>>)
    void start(TCallback &&callback, const Config &config = {})
    {
        using Callable = std::decay_t<TCallback>;
        static_assert(foundation::OnePointerCallable<Callable, const TMsg &>,
                      "an active object callback holds one pointer at most, is trivially copyable "
                      "and not mutable: capture this or one pointer, keep the rest in members");
        if constexpr (foundation::OnePointerCallable<Callable, const TMsg &>)
        {
            const Callable callable(std::forward<TCallback>(callback));
            launch(nullptr, Callback::Of(callable), config);
        }
    }

    /**
     * @brief Wait until every accepted message is handled, then until the thread has ended
     *
     * On an object that does not run, it does nothing, and the messages keep waiting.
     */
    void stop()
    {
        if (!m_thread.isStarted())
        {
            return;
        }
        {
            const std::lock_guard lock(m_section);
            m_isStopping = true;
        }
        m_wake.notify();
        m_thread.join();
    }

    using AbsActiveObject<TMsg>::postEvent;

    /**
     * @brief Post a message by move, where the OS can allocate
     * @param msg The message. When it is refused, it may have been moved from all the same
     * @return true if it is accepted, false if it is refused. A refusal is counted
     */
    [[nodiscard]] bool postEvent(TMsg &&msg)
        requires(os::CriticalSection::CAN_ALLOCATE)
    {
        return post(std::move(msg));
    }

    /** @brief See AbsActiveObject. It can also be called in an interrupt, where the OS has them */
    [[nodiscard]] std::uint32_t refusedCount() const override
    {
        const std::lock_guard lock(m_section);
        return m_refusedNb;
    }

    /* ## Types */
  private:
    using Callback = foundation::PointerCallback<const TMsg &>;

    using Queue = std::conditional_t<CAPACITY == detail::UNLIMITED,
                                     detail::UnlimitedQueue<TMsg>,
                                     detail::FixedQueue<TMsg, CAPACITY>>;

    /* ## Methods */
  private:
    bool doPostEvent(const TMsg &msg) override
    {
        return post(msg);
    }

    /** @brief Post a message, by copy or by move */
    template <typename TArg>
    bool post(TArg &&msg)
    {
        // If it is refused, what is prepared is destroyed at the end, outside the section
        auto &&prepared = Queue::Prepare(std::forward<TArg>(msg));
        bool isAccepted = false;
        {
            const std::lock_guard lock(m_section);
            isAccepted = !m_isEnded && m_queue.push(std::forward<decltype(prepared)>(prepared));
            if (!isAccepted && m_refusedNb < std::numeric_limits<std::uint32_t>::max())
            {
                ++m_refusedNb;
            }
        }
        if (isAccepted)
        {
            m_wake.notify();
        }
        return isAccepted;
    }

    /**
     * @brief Start the thread
     * @param handler Whose onStart() is called, null if there is none
     * @param callback Called with each message
     */
    void launch(AbsActiveObjectHandler<TMsg> *handler, Callback callback, const Config &config)
    {
        // If it runs, nothing changes under its thread: the start below is the assertion
        if (!m_thread.isStarted())
        {
            m_handler = handler;
            m_callback = callback;
            const std::lock_guard lock(m_section);
            m_isStopping = false;
            m_isEnded = false;
        }
        m_thread.start(config, [this]() { run(); });
    }

    /** @brief Body of the thread */
    void run()
    {
        if (m_handler != nullptr)
        {
            m_handler->onStart();
        }
        while (const TMsg *msg = waitForMessage())
        {
            // In its slot, which is freed afterwards
            m_callback(*msg);
            m_queue.pop(m_section);
        }
    }

    /**
     * @brief Wait for a message
     *
     * The queue is read before each wait: one notification may stand for several messages.
     *
     * @return The oldest one, null once the object is asked to stop and the queue is empty
     */
    const TMsg *waitForMessage()
    {
        while (true)
        {
            {
                const std::lock_guard lock(m_section);
                if (const TMsg *msg = m_queue.front(); msg != nullptr)
                {
                    return msg;
                }
                if (m_isStopping)
                {
                    // In the same section as the look at the queue: a post comes before, and is
                    // handled, or after, and is refused
                    m_isEnded = true;
                    return nullptr;
                }
            }
            m_wake.wait();
        }
    }

    /* ## Data members */
  private:
    /** @brief Held by each access to the queue, to the two flags and to the number of refusals */
    mutable os::CriticalSection m_section;

    Queue m_queue;

    /** @brief Whether the thread ends once the queue is empty */
    bool m_isStopping = false;

    /** @brief Whether the thread has ended, and nothing more would be handled */
    bool m_isEnded = false;

    std::uint32_t m_refusedNb = 0;

    /** @brief Whose onStart() is called, null if there is none. The thread reads it, as the next */
    AbsActiveObjectHandler<TMsg> *m_handler = nullptr;

    /** @brief Called with each message */
    Callback m_callback;

    /** @brief Notified when a message is accepted, and by stop() */
    os::Notification m_wake;

    os::Thread m_thread;
};

/**
 * @brief An ActiveObject whose queue has no limit: each message is allocated
 *
 * A post is only refused after stop(), so nothing slows down a source faster than the handler: the
 * memory grows instead. It only builds where the OS can allocate. Prefer an ActiveObject with a
 * capacity, on Linux too, when the sources can be faster than the handler.
 *
 * @tparam TMsg The type of the messages, as for ActiveObject
 */
template <typename TMsg>
using HeapActiveObject = ActiveObject<TMsg, detail::UNLIMITED>;

} // namespace act::ao
