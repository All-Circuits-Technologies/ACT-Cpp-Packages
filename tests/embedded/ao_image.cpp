// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file ao_image.cpp
 * @brief The image of embedded_base.cpp, whose task also uses two active objects
 *
 * What both have must stay the same: their difference is the size of act_ao, with the stacks of its
 * two objects.
 */

#include "act_ao/abs_active_object_handler.hpp"
#include "act_ao/active_object.hpp"
#include "act_os/mutex.hpp"
#include "act_os/thread.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace
{

constexpr UBaseType_t TaskPriority = 1;
constexpr std::size_t CAPACITY = 10;
constexpr std::size_t STACK_BYTES = 512;

struct Order
{
    std::int32_t position = 0;
    std::int32_t speed = 0;
};

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): all the memory is static
act::os::Mutex mutex;

/** @brief Volatile, so that the compiler keeps what the mutex protects */
volatile int counter = 0;

/** @brief Handles the orders of an object */
class Mover final : public act::ao::AbsActiveObjectHandler<Order>
{
  public:
    void onStart() override
    {
        counter = 1;
    }

    void handle(const Order &msg) override
    {
        counter = counter + msg.position;
    }
};

Mover mover;
act::ao::ActiveObject<Order, CAPACITY> orders;
act::ao::ActiveObject<std::uint32_t, CAPACITY> presses;
act::os::ThreadStack<STACK_BYTES> ordersStack;
act::os::ThreadStack<STACK_BYTES> pressesStack;

std::array<StackType_t, configMINIMAL_STACK_SIZE> stack;
StaticTask_t task;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void UseActiveObjects()
{
    orders.start(mover, {.name = "orders", .priority = 2, .stack = ordersStack});
    presses.start([](const std::uint32_t &key) { counter = counter + static_cast<int>(key); },
                  {.name = "presses", .priority = 2, .stack = pressesStack});

    if (!orders.postEvent({.position = 1, .speed = 2}) || !presses.postEvent(1))
    {
        counter = static_cast<int>(orders.refusedCount() + presses.refusedCount());
    }

    // The next turn starts them again
    orders.stop();
    presses.stop();
}

[[noreturn]] void Run(void * /*parameters*/)
{
    while (true)
    {
        {
            const std::lock_guard lock(mutex);
            counter = counter + 1;
        }
        if (const std::unique_lock lock(mutex, std::try_to_lock); lock.owns_lock())
        {
            counter = counter + 1;
        }
        UseActiveObjects();
        vTaskDelay(1);
    }
}

} // namespace

int main()
{
    xTaskCreateStatic(Run, "task", stack.size(), nullptr, TaskPriority, stack.data(), &task);
    vTaskStartScheduler();
}
