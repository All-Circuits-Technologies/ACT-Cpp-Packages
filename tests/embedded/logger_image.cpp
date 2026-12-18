// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file logger_image.cpp
 * @brief The image of embedded_base.cpp, with a task that also logs
 *
 * What both have must stay the same: their difference is the size of act_logger.
 */

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"
#include "act_os/mutex.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <mutex>
#include <string_view>

namespace
{

constexpr UBaseType_t TaskPriority = 1;

/** @brief In words: a line is built on the stack */
constexpr std::size_t StackSize = 512;

/** @brief Copies the line to a buffer, as a driver does for a DMA */
class BufferOutput final : public act::logger::AbsLogOutput
{
  public:
    using AbsLogOutput::AbsLogOutput;

    void write(act::foundation::LogsLevel::Enum /*level*/, std::string_view line) override
    {
        std::copy_n(line.begin(), std::min(line.size(), m_buffer.size()), m_buffer.begin());
    }

  private:
    static constexpr std::size_t BUFFER_LENGTH = 128;

    /** @brief Volatile, so that the compiler keeps the line */
    std::array<volatile char, BUFFER_LENGTH> m_buffer{};
};

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): all the memory is static
act::os::Mutex mutex;

/** @brief Volatile, so that the compiler keeps what the mutex protects */
volatile int counter = 0;

constexpr act::logger::DefaultLogLayout layout;
BufferOutput output(layout);
act::logger::LogManager manager;

std::array<StackType_t, StackSize> stack;
StaticTask_t task;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void Log()
{
    // Destroyed at the end, so that the image also has their destructor
    const act::logger::Logger app("app", manager);
    const act::logger::Logger motor("motor", app);

    app.info("KEPT");
    motor.info("KEPT {} {}", counter, "mm");
    motor.infoStream() << "KEPT " << counter;

    app.debug("DROPPED text");
    motor.debug("DROPPED format {} {}", counter, "mm");
    motor.debugStream() << "DROPPED stream " << counter;
}

[[noreturn]] void Run(void * /*parameters*/)
{
    manager.addOutput(output);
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
        Log();
        vTaskDelay(1);
    }
}

} // namespace

int main()
{
    xTaskCreateStatic(Run, "task", stack.size(), nullptr, TaskPriority, stack.data(), &task);
    vTaskStartScheduler();
}
