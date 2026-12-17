// SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_stream/abs_stream.hpp"
#include "act_stream/stream_subscription.hpp"

namespace act::stream
{

/**
 * @brief An event stream: each emission calls the subscribers, and no value is kept
 *
 * Its owner emits, and shows it to the others as an AbsStream, which tells the rules of the
 * delivery.
 *
 * @code
 * Stream<int> stream;
 * auto subscription = stream.subscribe([this](const int &value) { onValue(value); });
 * stream.emit(42);       // Calls onValue(42)
 * subscription.cancel(); // Or its destruction
 * @endcode
 */
template <typename T>
class Stream final : public AbsStream<T>
{
    /* ## Constructors */
  public:
    /** @brief Create a stream with no subscription */
    Stream() = default;

    /** @brief Leave empty the subscriptions still attached */
    ~Stream() = default;

    Stream(const Stream &) = delete;
    Stream &operator=(const Stream &) = delete;
    Stream(Stream &&) = delete;
    Stream &operator=(Stream &&) = delete;

    /* ## Methods */
  public:
    using AbsStream<T>::emit;
};

} // namespace act::stream
