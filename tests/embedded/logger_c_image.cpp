// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file logger_c_image.cpp
 * @brief Image of the kernel with a task that gives a logger to a component in C
 */

#include "logger_c_component.h"

#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.h"
#include "act_logger/logger.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <algorithm>
#include <array>
#include <cstddef>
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
constexpr act::logger::DefaultLogLayout layout;
BufferOutput output(layout);
act::logger::LogManager manager;

std::array<StackType_t, StackSize> stack;
StaticTask_t task;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

[[noreturn]] void Run(void * /*parameters*/)
{
    const act::logger::Logger app("app", manager);
    const act::logger::Logger component("component", app);

    manager.addOutput(output);
    component_init(act::logger::toHandle(component));
    while (true)
    {
        component_run();
        vTaskDelay(1);
    }
}

} // namespace

int main()
{
    xTaskCreateStatic(Run, "task", stack.size(), nullptr, TaskPriority, stack.data(), &task);
    vTaskStartScheduler();
}
