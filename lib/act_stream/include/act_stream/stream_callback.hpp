// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <new>
#include <type_traits>

namespace act::stream
{

/**
 * @brief A callable a stream can hold: called as const with a const T &, no larger than a pointer,
 *        trivially copyable and trivially destructible
 *
 * It is a lambda that captures this, a pointer, a reference or a small number, or a function. It is
 * neither a std::function, a pointer to a member function, a mutable lambda, nor anything larger
 * than a pointer.
 */
template <typename TCallback, typename T>
concept StreamCallback =
    std::invocable<const TCallback &, const T &> && (sizeof(TCallback) <= sizeof(void *)) &&
    (alignof(TCallback) <= alignof(void *)) && std::is_trivially_copyable_v<TCallback> &&
    std::is_trivially_destructible_v<TCallback>;

/**
 * @brief A stream callback in two words: its bytes, and the function that calls them
 *
 * A delivery calls a copy on its own stack, so a callback may destroy the subscription that holds
 * it.
 */
template <typename T>
class StoredCallback
{
    /* ## Constructors */
  public:
    /** @brief Create an empty callback, which must not be called */
    StoredCallback() = default;

    /* ## Methods */
  public:
    /** @brief Store a copy of a callable */
    template <typename TCallback>
        requires StreamCallback<TCallback, T>
    static StoredCallback Of(const TCallback &callable)
    {
        StoredCallback stored;
        ::new (static_cast<void *>(stored.m_buffer.data())) TCallback(callable);
        stored.m_invoke = &Invoke<TCallback>;
        return stored;
    }

    /** @brief Call the callable with a value */
    void operator()(const T &value) const
    {
        m_invoke(m_buffer.data(), value);
    }

    /* ## Methods */
  private:
    /** @brief Call the callable of a given type that a buffer holds */
    template <typename TCallback>
    static void Invoke(const void *buffer, const T &value)
    {
        (*std::launder(static_cast<const TCallback *>(buffer)))(value);
    }

    /* ## Data members */
  private:
    /** @brief The bytes of the callable */
    alignas(void *) std::array<std::byte, sizeof(void *)> m_buffer{};

    /** @brief The function that calls the callable, null when empty */
    void (*m_invoke)(const void *buffer, const T &value) = nullptr;
};

} // namespace act::stream
