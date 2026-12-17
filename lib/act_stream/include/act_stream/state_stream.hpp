// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_stream/abs_state_stream.hpp"
#include "act_stream/stream_subscription.hpp"

namespace act::stream
{

/**
 * @brief A state stream: it keeps its last value, and each emission calls the subscribers
 *
 * Its owner emits, and shows it to the others as an AbsStateStream, which tells the rules of the
 * delivery and of value().
 *
 * @code
 * StateStream<int> stream{0};
 * auto subscription = stream.subscribe([this](const int &value) { onValue(value); });
 * stream.emit(42);                // Keeps 42, then calls onValue(42)
 * const int now = stream.value(); // 42
 * @endcode
 */
template <typename T>
class StateStream final : public AbsStateStream<T>
{
    /* ## Constructors */
  public:
    /**
     * @brief Create a state stream with no subscription
     * @param initial The value before any emission
     */
    explicit StateStream(const T &initial)
        : AbsStateStream<T>(initial)
    {
    }

    /** @brief Leave empty the subscriptions still attached */
    ~StateStream() = default;

    StateStream(const StateStream &) = delete;
    StateStream &operator=(const StateStream &) = delete;
    StateStream(StateStream &&) = delete;
    StateStream &operator=(StateStream &&) = delete;

    /* ## Methods */
  public:
    using AbsStateStream<T>::emit;
};

} // namespace act::stream
