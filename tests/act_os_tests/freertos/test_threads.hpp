// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#pragma once

#include "act_os/thread.hpp"

#include "fake_interrupt.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <deque>
#include <functional>
#include <utility>

namespace act::os
{

/**
 * @brief Task that runs a body once. Its destructor waits for the end of the body
 *
 * @warning The body must not allocate nor print: a task preempted inside the C library of the PC
 *          keeps its locks, and can block the others for ever.
 */
class TestTask
{
    /* ## Constructors */
  public:
    TestTask(std::function<void()> body, UBaseType_t priority)
        : m_body(std::move(body)),
          m_handle(xTaskCreateStatic(&TestTask::Run,
                                     "test",
                                     configMINIMAL_STACK_SIZE,
                                     this,
                                     priority,
                                     m_stack.data(),
                                     &m_control))
    {
    }

    TestTask(const TestTask &) = delete;
    TestTask &operator=(const TestTask &) = delete;

    ~TestTask()
    {
        // The state is not enough: the kernel may give this one for a task that waits for a mutex
        while (!m_isDone || eTaskGetState(m_handle) != eSuspended)
        {
            vTaskDelay(1);
        }
        vTaskDelete(m_handle);
    }

    /* ## Methods */
  private:
    /** @brief Entry point of the task, which its destructor deletes */
    static void Run(void *self)
    {
        auto &task = *static_cast<TestTask *>(self);
        task.m_body();
        task.m_isDone = true;
        vTaskSuspend(nullptr);
    }

    /* ## Data members */
  private:
    std::function<void()> m_body;
    std::atomic<bool> m_isDone = false;
    StaticTask_t m_control{};
    std::array<StackType_t, configMINIMAL_STACK_SIZE> m_stack{};
    TaskHandle_t m_handle;
};

/**
 * @brief Thread that starts a body at once, at the priority of its creator. Its destructor waits
 *        for the end of the body
 *
 * @warning The body has the limits of that of TestTask
 */
class TestThread
{
    /* ## Constructors */
  public:
    explicit TestThread(std::function<void()> body)
        : m_task(std::move(body), uxTaskPriorityGet(nullptr))
    {
    }

    /* ## Data members */
  private:
    TestTask m_task;
};

/** @brief The stack of TestConfig() for what starts before the scheduler, which no test takes */
constexpr std::size_t EARLY_STACK = 2;

/**
 * @brief Get the config of a thread
 * @param stack Which of the stacks: two threads that run together do not have the same
 * @param isUrgent Whether it is more urgent than the tests, or has their priority
 */
inline ThreadConfig TestConfig(std::size_t stack = 0, bool isUrgent = false)
{
    constexpr UBaseType_t testsPriority = 2;
    constexpr UBaseType_t urgentPriority = 4;
    static std::array<ThreadStack<configMINIMAL_STACK_SIZE * sizeof(StackType_t)>, EARLY_STACK + 1>
        STACKS;
    return {.name = "test",
            .priority = isUrgent ? urgentPriority : testsPriority,
            .stack = STACKS.at(stack)};
}

/** @brief Make the calling thread sleep. With 0, it only lets the others run */
inline void SleepMs(int durationMs)
{
    vTaskDelay(pdMS_TO_TICKS(durationMs));
}

/** @brief Run a body in an interrupt where the port has them: a simulated one here */
template <typename TBody>
void RunInInterrupt(const TBody &body)
{
    RunAsInterrupt(body);
}

/**
 * @brief Run the same body in several tasks at once, and wait for all of them
 */
inline void RunInThreads(int threadsNb, const std::function<void()> &body)
{
    std::deque<TestTask> tasks;

    // None starts before all are created, so this allocates without being preempted
    vTaskSuspendAll();
    for (int idx = 0; idx < threadsNb; ++idx)
    {
        tasks.emplace_back(body, uxTaskPriorityGet(nullptr));
    }
    xTaskResumeAll();
}

} // namespace act::os
