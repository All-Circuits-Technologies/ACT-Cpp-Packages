// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_foundation/pointer_callback.hpp"
#include "act_os_port/native_thread.hpp"
#include "act_os_port/thread_config.hpp" // IWYU pragma: export

#include <type_traits>
#include <utility>

namespace act::os
{

/**
 * @brief Thread that runs a body once, each time it is started
 *
 * It ends when its body returns: nothing can stop it from outside. Once joined, it can be started
 * again, with another body, and its memory is free.
 *
 * start(), join() and the destructor are called by one thread at a time.
 *
 * @warning These are mistakes of the caller, each an assertion of the port: starting it twice
 * without a join, joining it without a start, joining it from its own body, joining it from two
 * threads at once. Without assertions, each of them can block for ever or corrupt the memory.
 */
class Thread
{
    /* ## Constructors */
  public:
    /** @brief Create an object without a thread */
    constexpr Thread() = default;

    Thread(const Thread &) = delete;
    Thread &operator=(const Thread &) = delete;

    /** @brief Wait for the end of the body, if the thread is started */
    ~Thread()
    {
        if (isStarted())
        {
            join();
        }
    }

    /* ## Methods */
  public:
    /**
     * @brief Start the thread
     * @param config What the OS needs, whose fields are given by the port
     * @param callback The body. It holds one pointer at most, see foundation::OnePointerCallable.
     *                 What it points at must outlive the thread
     * @throws std::system_error On Linux only, if the OS refuses the thread. The object can then be
     *         started again
     */
    template <typename TCallback>
    void start(const ThreadConfig &config, TCallback &&callback)
    {
        using Callable = std::decay_t<TCallback>;
        static_assert(foundation::OnePointerCallable<Callable>,
                      "a thread callback holds one pointer at most, is trivially copyable and "
                      "not mutable: capture this or one pointer, keep the rest in members");
        if constexpr (foundation::OnePointerCallable<Callable>)
        {
            const Callable callable(std::forward<TCallback>(callback));
            launch(config, foundation::PointerCallback<>::Of(callable));
        }
    }

    /** @brief Wait for the end of the body. The object can then be started again */
    void join();

    /** @brief Tell if the thread was started and not joined since, even if its body has returned */
    [[nodiscard]] bool isStarted() const;

    /** @brief Tell if the caller runs in this thread */
    [[nodiscard]] bool isCurrent() const;

    /* ## Methods */
  private:
    /** @brief Create the thread of the OS, which runs the body */
    void launch(const ThreadConfig &config, foundation::PointerCallback<> body);

    /* ## Data members */
  private:
    /** @brief Thread of the OS, whose type is given by the port */
    NativeThread m_native;
};

} // namespace act::os
