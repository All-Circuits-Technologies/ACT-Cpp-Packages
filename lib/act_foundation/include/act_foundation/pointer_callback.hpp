// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

namespace act::foundation
{

/**
 * @brief A callable that PointerCallback can hold: called as const with the given arguments, no
 *        larger than a pointer, trivially copyable and trivially destructible
 *
 * It is a lambda that captures this, a pointer, a reference or a small number, or a function. It is
 * neither a std::function, a pointer to a member function, a mutable lambda, nor anything larger
 * than a pointer.
 */
template <typename TCallback, typename... TArgs>
concept OnePointerCallable =
    std::invocable<const TCallback &, TArgs...> && (sizeof(TCallback) <= sizeof(void *)) &&
    (alignof(TCallback) <= alignof(void *)) && std::is_trivially_copyable_v<TCallback> &&
    std::is_trivially_destructible_v<TCallback>;

/**
 * @brief A callback in two words: the bytes of a callable, and the function that calls them
 *
 * It allocates nothing, and is copied as two numbers. What the callable points at must outlive it.
 */
template <typename... TArgs>
class PointerCallback
{
    /* ## Constructors */
  public:
    /** @brief Create an empty callback, which must not be called */
    constexpr PointerCallback() = default;

    /* ## Methods */
  public:
    /** @brief Store a copy of a callable */
    template <typename TCallback>
        requires OnePointerCallable<TCallback, TArgs...>
    static PointerCallback Of(const TCallback &callable)
    {
        PointerCallback stored;
        ::new (static_cast<void *>(stored.m_buffer.data())) TCallback(callable);
        stored.m_invoke = &Invoke<TCallback>;
        return stored;
    }

    /** @brief Call the callable */
    void operator()(TArgs... args) const
    {
        m_invoke(m_buffer.data(), std::forward<TArgs>(args)...);
    }

    /** @brief Tell if there is a callable to call */
    explicit operator bool() const
    {
        return m_invoke != nullptr;
    }

    /* ## Methods */
  private:
    /** @brief Call the callable of a given type that a buffer holds */
    template <typename TCallback>
    static void Invoke(const void *buffer, TArgs... args)
    {
        (*std::launder(static_cast<const TCallback *>(buffer)))(std::forward<TArgs>(args)...);
    }

    /* ## Data members */
  private:
    /** @brief The bytes of the callable */
    alignas(void *) std::array<std::byte, sizeof(void *)> m_buffer{};

    /** @brief The function that calls the callable, null when empty */
    void (*m_invoke)(const void *buffer, TArgs... args) = nullptr;
};

} // namespace act::foundation
