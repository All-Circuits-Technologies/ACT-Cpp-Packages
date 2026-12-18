// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

namespace act::ao
{

/**
 * @brief What an active object calls, in its own thread, one call at a time
 *
 * A handler is never deleted through this interface: its destructor is protected and not virtual.
 *
 * @tparam TMsg The type of the messages
 */
template <typename TMsg>
class AbsActiveObjectHandler
{
    /* ## Methods */
  public:
    /**
     * @brief Called once per start, before the first message, even one posted before the start
     *
     * It does nothing by default.
     */
    virtual void onStart()
    {
    }

    /**
     * @brief Handle a message, in the order they were accepted
     * @param msg The message, valid until this returns
     */
    // NOLINTNEXTLINE(portability-template-virtual-member-function): it is pure
    virtual void handle(const TMsg &msg) = 0;

    /* ## Constructors */
  protected:
    AbsActiveObjectHandler() = default;

    /** @brief Not virtual: a handler is never deleted through the interface */
    ~AbsActiveObjectHandler() = default;

    // Protected: a handler is never sliced
    AbsActiveObjectHandler(const AbsActiveObjectHandler &) = default;
    AbsActiveObjectHandler &operator=(const AbsActiveObjectHandler &) = default;
    AbsActiveObjectHandler(AbsActiveObjectHandler &&) noexcept = default;
    AbsActiveObjectHandler &operator=(AbsActiveObjectHandler &&) noexcept = default;
};

} // namespace act::ao
