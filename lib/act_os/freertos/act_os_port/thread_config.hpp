// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "FreeRTOS.h"

#include <array>
#include <cstddef>
#include <span>

namespace act::os
{

/**
 * @brief Memory of the stack of a thread, usually a static object
 *
 * It outlives the thread, and serves one thread at a time.
 *
 * @tparam BYTES Its size, rounded up to the words of the kernel
 */
template <std::size_t BYTES>
struct ThreadStack
{
    std::array<StackType_t, (BYTES + sizeof(StackType_t) - 1) / sizeof(StackType_t)> words;
};

/** @brief Priority of a thread. Without a default value, so that a config always gives it */
class ThreadPriority
{
    /* ## Constructors */
  public:
    // The compiler prints this line when a config has no priority
    ThreadPriority() = delete; // A ThreadConfig needs its .priority

    /**
     * @brief Implicit, for a config to give a number
     * @param value From 1 to configMAX_PRIORITIES - 1, which is the most urgent
     */
    // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions): as said above
    constexpr ThreadPriority(UBaseType_t value)
        : m_value(value)
    {
    }

    /* ## Methods */
  public:
    /** @brief Get the priority, as the kernel counts it */
    [[nodiscard]] constexpr UBaseType_t value() const
    {
        return m_value;
    }

    /* ## Data members */
  private:
    UBaseType_t m_value;
};

/** @brief Reference to a ThreadStack. Without a default value, so that a config always gives it */
class ThreadStackRef
{
    /* ## Constructors */
  public:
    // The compiler prints this line when a config has no stack
    ThreadStackRef() = delete; // A ThreadConfig needs its .stack, made from a static ThreadStack

    /**
     * @brief Implicit, for a config to give a ThreadStack
     * @param stack The memory, which must outlive the thread
     */
    template <std::size_t BYTES>
    // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions): as said above
    constexpr ThreadStackRef(ThreadStack<BYTES> &stack)
        : m_words(stack.words)
    {
    }

    /* ## Methods */
  public:
    /** @brief Get the words of the stack */
    [[nodiscard]] constexpr std::span<StackType_t> words() const
    {
        return m_words;
    }

    /* ## Data members */
  private:
    std::span<StackType_t> m_words;
};

/** @brief What a thread is started with. It does not build without a priority and a stack */
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init,hicpp-member-init): which is the intent
struct ThreadConfig
{
    /**
     * @brief Name for the debugger, which a null pointer leaves empty
     *
     * The kernel keeps its first configMAX_TASK_NAME_LEN - 1 characters.
     */
    const char *name = "";

    /** @brief From 1 to configMAX_PRIORITIES - 1, which is the most urgent */
    ThreadPriority priority;

    /** @brief A ThreadStack of configMINIMAL_STACK_SIZE words at least */
    ThreadStackRef stack;
};

} // namespace act::os
