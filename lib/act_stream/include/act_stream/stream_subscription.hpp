// SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"

#include <atomic>

namespace act::stream
{

// Defined by act_stream/abs_stream.hpp, which the methods below call
template <typename T>
class AbsStream;

/**
 * @brief A subscription to a stream, whose callback is called by each emission until it is detached
 *
 * cancel(), the destructor and a move assignment over it detach it. Once one of them returns, the
 * callback does not run and is never called again: from another thread, the call waits for the end
 * of the delivery in progress. From the callback itself, it returns at once.
 *
 * - A subscription that is moved keeps its place in the order of the calls. The one moved from is
 *   empty.
 * - A subscription whose stream is destroyed is empty.
 * - Two threads may cancel() the same one, and its owner may destroy or move it while its callback
 *   detaches it. Any other use of one subscription by two threads at once is a race.
 */
template <typename T>
class StreamSubscription
{
    /* ## Constructors */
  public:
    /** @brief Create an empty subscription, attached to no stream */
    StreamSubscription() = default;

    /** @brief Detach the subscription */
    ~StreamSubscription()
    {
        AbsStream<T>::Release(*this, AbsStream<T>::Detach::DESTROY);
    }

    StreamSubscription(const StreamSubscription &) = delete;
    StreamSubscription &operator=(const StreamSubscription &) = delete;

    /** @brief Take the place of another subscription, which is left empty */
    StreamSubscription(StreamSubscription &&other) noexcept
    {
        AbsStream<T>::Move(other, *this);
    }

    /**
     * @brief Detach this subscription, then take the place of another, which is left empty
     *
     * The locks of two streams are taken one after the other, never one inside the other.
     */
    StreamSubscription &operator=(StreamSubscription &&other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }
        AbsStream<T>::Release(*this, AbsStream<T>::Detach::DESTROY);
        AbsStream<T>::Move(other, *this);
        return *this;
    }

    /* ## Methods */
  public:
    /** @brief Detach the subscription. A second call does nothing */
    void cancel()
    {
        AbsStream<T>::Release(*this, AbsStream<T>::Detach::CANCEL);
    }

    /* ## Constructors */
  private:
    friend class AbsStream<T>;

    static_assert(std::atomic<AbsStream<T> *>::is_always_lock_free);

    /** @brief Create a subscription at the end of the list of a stream */
    StreamSubscription(AbsStream<T> &stream, foundation::PointerCallback<const T &> callback)
        : m_callback(callback)
    {
        stream.link(*this);
    }

    /* ## Data members */
  private:
    /** @brief The next subscription of the stream, under the lock of the stream */
    StreamSubscription *m_next = nullptr;

    /** @brief The stream, null when empty */
    std::atomic<AbsStream<T> *> m_stream{nullptr};

    /** @brief What an emission calls */
    foundation::PointerCallback<const T &> m_callback;
};

} // namespace act::stream
