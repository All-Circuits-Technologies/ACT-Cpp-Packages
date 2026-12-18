// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "harness.hpp"

#include "esp_freertos_hooks.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <format>
#include <functional>
#include <string_view>

namespace act::espidf_tests
{
namespace
{

    constexpr std::uint32_t TASK_STACK_BYTES = 6144;

    // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): the state of the harness
    std::uint32_t passedNb = 0;
    std::uint32_t failedNb = 0;
    std::array<std::atomic<TickCall>, 2> tickCalls{};
    bool isHooked = false;
    // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

    /** @brief What a task of RunInTasks() receives */
    struct Job
    {
        const std::function<void(int)> *body;
        int index;
        SemaphoreHandle_t done;
    };

    void RunJob(void *parameter)
    {
        const Job &job = *static_cast<const Job *>(parameter);
        (*job.body)(job.index);
        xSemaphoreGive(job.done);
        vTaskDelete(nullptr);
    }

    template <BaseType_t CORE>
    void OnTick()
    {
        if (const TickCall call = tickCalls[CORE].load(); call != nullptr)
        {
            call();
        }
    }

} // namespace

void Print(std::string_view line)
{
    static_cast<void>(std::fwrite(line.data(), 1, line.size(), stdout));
    static_cast<void>(std::fputc('\n', stdout));
    static_cast<void>(std::fflush(stdout));
}

void Report(std::string_view name, bool isPassed, std::string_view detail)
{
    Print(std::format("{} {}{}{}",
                      isPassed ? "PASS" : "FAIL",
                      name,
                      detail.empty() ? "" : ": ",
                      detail));
    ++(isPassed ? passedNb : failedNb);
}

std::uint32_t PassedNb()
{
    return passedNb;
}

std::uint32_t FailedNb()
{
    return failedNb;
}

void RunInTasks(int tasksNb, const std::function<void(int index)> &body)
{
    constexpr int mostTasksNb = 4;
    std::array<Job, mostTasksNb> jobs{};
    SemaphoreHandle_t done = xSemaphoreCreateCounting(mostTasksNb, 0);
    for (int index = 0; index < tasksNb && index < mostTasksNb; ++index)
    {
        jobs.at(index) = {.body = &body, .index = index, .done = done};
        const BaseType_t core = index < 2 ? index : tskNO_AFFINITY;
        xTaskCreatePinnedToCore(&RunJob,
                                "check",
                                TASK_STACK_BYTES,
                                &jobs.at(index),
                                TASK_PRIORITY,
                                nullptr,
                                core);
    }
    for (int index = 0; index < tasksNb && index < mostTasksNb; ++index)
    {
        xSemaphoreTake(done, portMAX_DELAY);
    }
    vSemaphoreDelete(done);
}

void SetTickCall(BaseType_t core, TickCall call)
{
    if (!isHooked)
    {
        esp_register_freertos_tick_hook_for_cpu(&OnTick<0>, 0);
        esp_register_freertos_tick_hook_for_cpu(&OnTick<1>, 1);
        isHooked = true;
    }
    tickCalls.at(core) = call;
}

void SleepTicks(TickType_t ticks)
{
    vTaskDelay(ticks);
}

} // namespace act::espidf_tests
