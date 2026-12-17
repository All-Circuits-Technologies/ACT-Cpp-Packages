// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"
#include "act_os/assert.hpp"
#include "act_os/recursive_mutex.hpp"
#include "act_stream/stream_callback.hpp"
#include "act_stream/stream_subscription.hpp"

#include <cstdint>
#include <mutex>
#include <type_traits>
#include <utility>

namespace act::stream
{

/**
 * @brief What a stream shows to others: they subscribe, but cannot emit
 *
 * A stream calls its subscriptions in the order they were taken, in the thread that emits. It holds
 * its lock during the whole delivery.
 *
 * - Only an emission calls a callback: nothing is replayed to a new subscriber.
 * - A subscription taken during a delivery is not called by it. One detached before its turn is not
 *   called.
 * - A callback may subscribe, detach, move or destroy any subscription of its own stream, its own
 *   included, and emit again.
 * - Once a detach returns, the callback does not run and is never called again. There is one
 *   exception: when a callback emits again, one called by the inner delivery can detach the one
 * that the outer delivery is calling. The detach returns at once, and that one then goes on.
 * - After a move, the callback goes on through the new subscription. From another thread, the move
 *   waits for the end of the delivery in progress.
 * - Two threads that emit are served one after the other.
 *
 * A stream destroyed before its subscriptions leaves them empty. It must not be destroyed from one
 * of its callbacks, nor while another thread uses it or its subscriptions.
 *
 * @warning A stream is never used in an interrupt.
 *
 * @warning A callback runs under the lock of its stream. If it takes another lock, or uses another
 *          stream, no thread may use this stream while it holds that lock or delivers on that
 *          stream: both could wait for ever.
 */
template <typename T>
class AbsStream
{
    /* ## Constructors */
  public:
    AbsStream(const AbsStream &) = delete;
    AbsStream &operator=(const AbsStream &) = delete;
    AbsStream(AbsStream &&) = delete;
    AbsStream &operator=(AbsStream &&) = delete;

    /* ## Methods */
  public:
    /**
     * @brief Subscribe a callback, which the next emissions call
     *
     * The callback holds one pointer at most, see StreamCallback. A pointer has 4 bytes on many
     * microcontrollers and 8 on a 64-bit Linux, so a callback may only compile there. What it
     * points at must outlive the subscription.
     *
     * From another thread, this waits for the end of the delivery in progress.
     *
     * @return The subscription, which detaches the callback when it is destroyed
     */
    template <typename TCallback>
    [[nodiscard]] StreamSubscription<T> subscribe(TCallback &&callback)
    {
        using Callable = std::decay_t<TCallback>;
        static_assert(StreamCallback<Callable, T>,
                      "a stream callback holds one pointer at most, is trivially copyable and "
                      "not mutable: capture this or one pointer, keep the rest in members");
        const Callable callable(std::forward<TCallback>(callback));
        return StreamSubscription<T>(*this, foundation::PointerCallback<const T &>::Of(callable));
    }

    /* ## Constructors */
  protected:
    /** @brief Create a stream with no subscription */
    AbsStream() = default;

    /** @brief Leave empty the subscriptions still attached */
    ~AbsStream()
    {
        const std::lock_guard lock(m_lock);
        ACT_OS_ASSERT((m_frames == nullptr) && "a stream is not destroyed from its own callback");
        StreamSubscription<T> *node = m_head;
        while (node != nullptr)
        {
            StreamSubscription<T> *next = node->m_next;
            node->m_stream.store(nullptr);
            node->m_next = nullptr;
            node = next;
        }
        m_head = nullptr;
        m_tail = nullptr;
    }

    /* ## Methods */
  protected:
    /**
     * @brief Call every subscription with a value
     *
     * When a callback emits again, everyone gets the new value first, then this delivery goes on
     * with those left.
     */
    void emit(const T &value)
    {
        const std::lock_guard lock(m_lock);
        deliver(value, false);
    }

    /**
     * @brief Store a value, then call every subscription with it
     *
     * When a callback emits again, the delivery in progress ends: those left have a newer value
     * already.
     *
     * @param store Called with the value under the lock of the stream, before the delivery
     */
    template <typename TStore>
    void emitLatest(const T &value, const TStore &store)
    {
        const std::lock_guard lock(m_lock);
        store(value);
        deliver(value, true);
    }

    /* ## Types */
  private:
    friend class StreamSubscription<T>;

    /** @brief One delivery in progress, on the stack of the thread that holds the lock */
    struct Frame
    {
        /** @brief The delivery this one is nested in, or null */
        Frame *outer;

        /** @brief The subscription being called, or null */
        StreamSubscription<T> *current;

        /** @brief The next one to call, or null at the end */
        StreamSubscription<T> *next;

        /** @brief The last one to call, or null */
        StreamSubscription<T> *end;

        /** @brief The number of the emission */
        std::uint32_t sequence;

        /** @brief Whether current must be detached when it returns */
        bool currentDetached;
    };

    /** @brief What becomes of a subscription that is detached */
    enum class Detach : std::uint8_t
    {
        /** @brief It stays alive: the outermost delivery that calls it finishes the detach */
        CANCEL,

        /** @brief It is about to disappear: nothing may touch it afterwards */
        DESTROY,
    };

    /* ## Methods */
  private:
    /**
     * @brief End the call of the innermost frame, and finish the detach its callback asked for
     *
     * If an outer frame calls the same subscription, its callback still runs: that frame finishes
     * the detach. Until then the subscription keeps its stream, so another thread that detaches it
     * waits.
     */
    void endCall(Frame &frame)
    {
        if ((frame.current != nullptr) && frame.currentDetached)
        {
            const Frame *outer = frame.outer;
            while ((outer != nullptr) && (outer->current != frame.current))
            {
                outer = outer->outer;
            }
            if (outer == nullptr)
            {
                frame.current->m_stream.store(nullptr);
            }
        }
        frame.current = nullptr;
        frame.currentDetached = false;
    }

    /** @brief Unlinks a frame however its delivery ends, even when a callback throws */
    class FrameGuard
    {
      public:
        /** @brief Link a frame as the innermost delivery. The lock of the stream is held */
        FrameGuard(AbsStream &stream, Frame &frame)
            : m_stream(stream),
              m_frame(frame)
        {
            m_stream.m_frames = &m_frame;
        }

        /** @brief End the call in progress, if any, and unlink the frame */
        ~FrameGuard()
        {
            m_stream.endCall(m_frame);
            m_stream.m_frames = m_frame.outer;
        }

        FrameGuard(const FrameGuard &) = delete;
        FrameGuard &operator=(const FrameGuard &) = delete;
        FrameGuard(FrameGuard &&) = delete;
        FrameGuard &operator=(FrameGuard &&) = delete;

      private:
        AbsStream &m_stream;
        Frame &m_frame;
    };

    /**
     * @brief Call the subscriptions present at the start. The lock is held
     * @param latest Whether a nested emission ends this delivery
     */
    void deliver(const T &value, bool latest)
    {
        ++m_sequence;
        Frame frame{.outer = m_frames,
                    .current = nullptr,
                    .next = m_head,
                    .end = m_tail,
                    .sequence = m_sequence,
                    .currentDetached = false};
        const FrameGuard guard(*this, frame);
        while (frame.next != nullptr)
        {
            StreamSubscription<T> *node = frame.next;
            frame.next = (node == frame.end) ? nullptr : node->m_next;
            frame.current = node;
            // A copy on this stack: the callback may destroy its subscription
            const foundation::PointerCallback<const T &> callback = node->m_callback;
            callback(value);
            endCall(frame);
            if (latest && (m_sequence != frame.sequence))
            {
                break;
            }
        }
    }

    /** @brief Link a subscription, attached to no stream, at the end of the list */
    void link(StreamSubscription<T> &node)
    {
        const std::lock_guard lock(m_lock);
        node.m_stream.store(this);
        if (m_tail == nullptr)
        {
            m_head = &node;
        }
        else
        {
            m_tail->m_next = &node;
        }
        m_tail = &node;
    }

    /** @brief Where a subscription is in the list */
    struct Place
    {
        /** @brief The one before it, null for the first */
        StreamSubscription<T> *previous;

        /** @brief Whether it is in the list */
        bool linked;
    };

    /** @brief Find a subscription in the list */
    [[nodiscard]] Place find(const StreamSubscription<T> &node) const
    {
        Place place{.previous = nullptr, .linked = false};
        for (StreamSubscription<T> *it = m_head; it != nullptr; it = it->m_next)
        {
            if (it == &node)
            {
                place.linked = true;
                return place;
            }
            place.previous = it;
        }
        return Place{.previous = nullptr, .linked = false};
    }

    /** @brief Detach a subscription, and correct every delivery. The lock is held */
    void detach(StreamSubscription<T> &node, Detach how)
    {
        const auto [previous, linked] = find(node);
        bool pending = false;
        if (linked)
        {
            StreamSubscription<T> *after = node.m_next;
            if (previous == nullptr)
            {
                m_head = after;
            }
            else
            {
                previous->m_next = after;
            }
            if (m_tail == &node)
            {
                m_tail = previous;
            }
            node.m_next = nullptr;
            for (Frame *frame = m_frames; frame != nullptr; frame = frame->outer)
            {
                if (frame->end == &node)
                {
                    frame->end = previous;
                    if (frame->next == &node)
                    {
                        frame->next = nullptr;
                    }
                }
                else if (frame->next == &node)
                {
                    frame->next = after;
                }
            }
        }
        for (Frame *frame = m_frames; frame != nullptr; frame = frame->outer)
        {
            if (frame->current != &node)
            {
                continue;
            }
            if (how == Detach::CANCEL)
            {
                frame->currentDetached = true;
                pending = true;
            }
            else
            {
                frame->current = nullptr;
                frame->currentDetached = false;
            }
        }
        if (!pending)
        {
            node.m_stream.store(nullptr);
        }
    }

    /**
     * @brief Give the place of a subscription to an empty one, and correct every delivery
     *
     * The lock is held.
     */
    void relocate(StreamSubscription<T> &from, StreamSubscription<T> &to)
    {
        const auto [previous, linked] = find(from);
        if (linked)
        {
            if (previous == nullptr)
            {
                m_head = &to;
            }
            else
            {
                previous->m_next = &to;
            }
            if (m_tail == &from)
            {
                m_tail = &to;
            }
            to.m_next = from.m_next;
        }
        to.m_callback = from.m_callback;
        to.m_stream.store(this);
        from.m_stream.store(nullptr);
        from.m_next = nullptr;
        for (Frame *frame = m_frames; frame != nullptr; frame = frame->outer)
        {
            if (frame->next == &from)
            {
                frame->next = &to;
            }
            if (frame->end == &from)
            {
                frame->end = &to;
            }
            if (frame->current == &from)
            {
                frame->current = &to;
            }
        }
    }

    /**
     * @brief Detach a subscription from its stream, if any
     *
     * The stream read under the lock is the one that counts: a delivery may have ended the detach
     * since the first read.
     */
    static void Release(StreamSubscription<T> &node, Detach how)
    {
        AbsStream *stream = node.m_stream.load();
        if (stream == nullptr)
        {
            return;
        }
        const std::lock_guard lock(stream->m_lock);
        if (node.m_stream.load() == stream)
        {
            stream->detach(node, how);
        }
    }

    /** @brief Give the place of a subscription to an empty one, if it has a stream */
    static void Move(StreamSubscription<T> &from, StreamSubscription<T> &to)
    {
        AbsStream *stream = from.m_stream.load();
        if (stream == nullptr)
        {
            return;
        }
        const std::lock_guard lock(stream->m_lock);
        if (from.m_stream.load() == stream)
        {
            stream->relocate(from, to);
        }
    }

    /* ## Data members */
  private:
    /** @brief Held by each change and by each delivery */
    os::RecursiveMutex m_lock;

    /** @brief The first subscription */
    StreamSubscription<T> *m_head = nullptr;

    /** @brief The last subscription */
    StreamSubscription<T> *m_tail = nullptr;

    /** @brief The innermost delivery in progress */
    Frame *m_frames = nullptr;

    /** @brief The number of emissions so far */
    std::uint32_t m_sequence = 0;
};

} // namespace act::stream
