// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include <cstdint>

namespace act::ao
{

/**
 * @brief An active object, seen by those who post to it
 *
 * Its thread handles the messages one at a time, in the order they were accepted.
 *
 * An object is never deleted through this interface: its destructor is protected and not virtual.
 *
 * @tparam TMsg The type of the messages
 */
template <typename TMsg>
class AbsActiveObject
{
    /* ## Methods */
  public:
    /**
     * @brief Post a message, from any thread, and from an interrupt where the implementation says
     * so
     *
     * It never waits for the handler. It is not virtual: some compilers ignore [[nodiscard]] on a
     * virtual call.
     *
     * @param msg The message, copied when it is accepted
     * @return true if it is accepted, false if it is refused. A refusal is counted
     */
    [[nodiscard]] bool postEvent(const TMsg &msg)
    {
        return doPostEvent(msg);
    }

    /**
     * @brief Get the number of posts refused since the construction, from any thread
     *
     * It stops at UINT32_MAX.
     */
    // NOLINTNEXTLINE(portability-template-virtual-member-function): it is pure
    [[nodiscard]] virtual std::uint32_t refusedCount() const = 0;

    /* ## Constructors */
  protected:
    AbsActiveObject() = default;

    /** @brief Not virtual: an object is never deleted through the interface */
    ~AbsActiveObject() = default;

    // Protected: an object is never sliced
    AbsActiveObject(const AbsActiveObject &) = default;
    AbsActiveObject &operator=(const AbsActiveObject &) = default;
    AbsActiveObject(AbsActiveObject &&) noexcept = default;
    AbsActiveObject &operator=(AbsActiveObject &&) noexcept = default;

    /* ## Methods */
  protected:
    /** @brief Post of the implementation, see postEvent() */
    // NOLINTNEXTLINE(portability-template-virtual-member-function): it is pure
    virtual bool doPostEvent(const TMsg &msg) = 0;
};

} // namespace act::ao
