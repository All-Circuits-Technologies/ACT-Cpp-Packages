// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

#include "act_os/thread.hpp"

#include "act_foundation/pointer_callback.hpp"
#include "act_os_port/kernel.hpp"
#include "act_os_port/native_thread.hpp"
#include "act_os_port/thread_config.hpp"
#include "kernel_state.hpp"

#include <span>

namespace act::os
{
namespace
{

    /**
     * @brief Entry point of the task
     *
     * At its end, the task leaves its deletion to join(): a task that deletes itself is still used
     * by the kernel until the idle task runs.
     */
    void Run(void *parameter)
    {
        auto &native = *static_cast<NativeThread *>(parameter);
        native.task = xTaskGetCurrentTaskHandle();
        native.body();
        native.ended.notify();
        while (true)
        {
            vTaskSuspend(nullptr);
        }
    }

    /**
     * @brief Tell that the calling task joins
     *
     * @return false if another task joins already
     */
    bool TakeJoin(NativeThread &native)
    {
        EnterKernelSection();
        const bool isTaken = !native.isJoining;
        native.isJoining = true;
        ExitKernelSection();
        return isTaken;
    }

} // namespace

void Thread::launch(const ThreadConfig &config, foundation::PointerCallback<> body)
{
    const UBaseType_t priority = config.priority.value();
    const std::span<StackType_t> stack = config.stack.words();
    configASSERT(!IsInInterrupt());
    configASSERT(!isStarted());
    configASSERT(priority > tskIDLE_PRIORITY);
    configASSERT(priority < configMAX_PRIORITIES);
    configASSERT(stack.size() >= configMINIMAL_STACK_SIZE);

    m_native.body = body;
    m_native.isStarted = true;
    CreateTask(&Run, &m_native, config, m_native.control);
}

void Thread::join()
{
    configASSERT(!isCurrent());
    // Before the look at isStarted, which the other one is about to clear
    [[maybe_unused]] const bool isTheOnlyJoin = TakeJoin(m_native);
    configASSERT(isTheOnlyJoin);
    configASSERT(isStarted());

    m_native.ended.wait();
    // The task is suspended, or about to be: it uses nothing of the object any more
    WaitUntilNotRunning(m_native.task);
    vTaskDelete(m_native.task);
    m_native.task = nullptr;
    m_native.isStarted = false;
    m_native.isJoining = false;
}

bool Thread::isStarted() const
{
    return m_native.isStarted;
}

bool Thread::isCurrent() const
{
    TaskHandle_t task = m_native.task;
    return task != nullptr && task == xTaskGetCurrentTaskHandle();
}

} // namespace act::os
