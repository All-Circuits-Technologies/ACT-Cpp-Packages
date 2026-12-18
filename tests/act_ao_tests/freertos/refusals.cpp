// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file refusals.cpp
 * @brief Builds as it is, and not with one of the mistakes that the tests of the build define
 */

#include "act_ao/active_object.hpp"
#include "act_os/thread.hpp"

#include "FreeRTOS.h"

#include <string>

namespace act::ao
{
namespace
{

#ifdef WITH_A_STRING
    using Message = std::string;
#else
    using Message = int;
#endif

#ifdef WITHOUT_CAPACITY
    using Object = HeapActiveObject<Message>;
#else
    using Object = ActiveObject<Message, 4>;
#endif

    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the memory of a task
    os::ThreadStack<sizeof(StackType_t) * configMINIMAL_STACK_SIZE> STACK;

} // namespace

/** @brief Use an object with the types and the arguments that the mistakes change */
void Use(int &first, [[maybe_unused]] int &second)
{
    Object object;
#if defined(WITHOUT_CONFIG)
    object.start([&first](const Message &) { ++first; });
#elif defined(WITH_TWO_POINTERS)
    object.start([&first, &second](const Message &) { first = second; },
                 {.priority = 1, .stack = STACK});
#else
    object.start([&first](const Message &) { ++first; }, {.priority = 1, .stack = STACK});
#endif
    static_cast<void>(object.postEvent(Message()));
}

} // namespace act::ao
