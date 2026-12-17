// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file stream_image.cpp
 * @brief The image of embedded_base.cpp, with a task that also uses streams
 *
 * What both have must stay the same: their difference is the size of act_stream.
 */

#include "act_os/mutex.hpp"
#include "act_stream/state_stream.hpp"
#include "act_stream/stream.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <cstdint>
#include <mutex>
#include <utility>

namespace
{

constexpr UBaseType_t TaskPriority = 1;

struct Position
{
    std::int32_t x = 0;
    std::int32_t y = 0;
};

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): all the memory is static
act::os::Mutex mutex;

/** @brief Volatile, so that the compiler keeps what the mutex protects */
volatile int counter = 0;

act::stream::Stream<std::uint32_t> presses;
act::stream::StateStream<Position> position{Position{.x = 0, .y = 0}};

std::array<StackType_t, configMINIMAL_STACK_SIZE> stack;
StaticTask_t task;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void UseStreams()
{
    auto onPress = presses.subscribe(
        [](const std::uint32_t &key) { counter = counter + static_cast<int>(key); });
    const auto onMove = position.subscribe([](const Position &at) { counter = counter + at.x; });

    presses.emit(1);
    position.emit(Position{.x = counter, .y = 1});
    counter = counter + position.value().y;

    auto moved = std::move(onPress);
    moved.cancel();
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
        UseStreams();
        vTaskDelay(1);
    }
}

} // namespace

int main()
{
    xTaskCreateStatic(Run, "task", stack.size(), nullptr, TaskPriority, stack.data(), &task);
    vTaskStartScheduler();
}
