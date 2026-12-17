// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/mutex.hpp"
#include "act_stream/abs_stream.hpp"

#include <mutex>
#include <type_traits>

namespace act::stream
{

/**
 * @brief What a state stream shows to others: they subscribe and read its value, but cannot emit
 *
 * The rules of the delivery are those of AbsStream, except when a callback emits again: everyone
 * gets the new value, then the outer delivery ends, since those it had not called have a newer
 * value already. So everyone ends on the last value, the one of value().
 */
template <typename T>
class AbsStateStream : public AbsStream<T>
{
    static_assert(std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>,
                  "the value of a state stream is copied");

    /* ## Constructors */
  public:
    AbsStateStream(const AbsStateStream &) = delete;
    AbsStateStream &operator=(const AbsStateStream &) = delete;
    AbsStateStream(AbsStateStream &&) = delete;
    AbsStateStream &operator=(AbsStateStream &&) = delete;

    /* ## Methods */
  public:
    /**
     * @brief Get a copy of the current value: the last one emitted, or else the initial one
     *
     * It never waits for a callback. From a callback, it is the value delivered or a newer one. The
     * copy is made under a mutex of its own.
     *
     * @warning It must not be called in an interrupt nor in a critical section
     */
    [[nodiscard]] T value() const
    {
        const std::lock_guard lock(m_valueLock);
        return m_value;
    }

    /* ## Constructors */
  protected:
    /**
     * @brief Create a state stream with no subscription
     * @param initial The value before any emission
     */
    // NOLINTNEXTLINE(modernize-pass-by-value): a value is always given by reference, as to emit()
    explicit AbsStateStream(const T &initial)
        : m_value(initial)
    {
    }

    /** @brief Leave empty the subscriptions still attached */
    ~AbsStateStream() = default;

    /* ## Methods */
  protected:
    /** @brief Keep a value, then call every subscription with it */
    void emit(const T &value)
    {
        this->emitLatest(value, [this](const T &latest) {
            const std::lock_guard lock(m_valueLock);
            m_value = latest;
        });
    }

    /* ## Data members */
  private:
    /** @brief Held during each copy of the value, never during a callback */
    mutable os::Mutex m_valueLock;

    /** @brief The value of the last emission, or the initial one */
    T m_value;
};

} // namespace act::stream
