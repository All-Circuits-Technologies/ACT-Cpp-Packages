// SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file FreeRTOSConfig.h
 * @brief Configuration of the kernel for the unit tests, on its POSIX port
 */

#pragma once

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define configUSE_PREEMPTION 1
#define configUSE_TIME_SLICING 1
#define configTICK_RATE_HZ 1000
#define configTICK_TYPE_WIDTH_IN_BITS TICK_TYPE_WIDTH_32_BITS
/*
 * 4096 ticks before the overflow of the count, which the tests pass in their first seconds. The
 * POSIX port ignores the width above: its count has the 64 bits of a long
 */
#define configINITIAL_TICK_COUNT ((TickType_t)0 - 0x1000U)
#define configMAX_PRIORITIES 6
/* Only holds the data of the port: the stack the task runs on is the one of its pthread */
#define configMINIMAL_STACK_SIZE 256
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 0
#define configUSE_TIMERS 0
#define configCHECK_FOR_STACK_OVERFLOW 0

#define configSUPPORT_STATIC_ALLOCATION 1
#define configSUPPORT_DYNAMIC_ALLOCATION 0
#define configKERNEL_PROVIDED_STATIC_MEMORY 1

#define configUSE_MUTEXES 1
#define configUSE_RECURSIVE_MUTEXES 1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES 2
#define INCLUDE_xTaskGetSchedulerState 1
#define INCLUDE_xSemaphoreGetMutexHolder 1
#define INCLUDE_xTaskGetCurrentTaskHandle 1
#define INCLUDE_vTaskDelete 1
#define INCLUDE_vTaskSuspend 1

/*
 * The POSIX port does not tell if it runs in an interrupt. The tests define it, with a task that
 * plays the interrupt. Its type is BaseType_t, which is not declared yet.
 */
#ifdef __cplusplus
extern "C"
#endif
    long xPortIsInsideInterrupt(void);

/* For the tests themselves */
#define INCLUDE_eTaskGetState 1
#define INCLUDE_uxTaskPriorityGet 1
#define INCLUDE_vTaskDelay 1

/*
 * Not assert(), which a release build removes. A critical section of this port blocks the signals,
 * and abort() skips the handler of a blocked SIGABRT.
 */
#define configASSERT(condition)                                                                    \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            fprintf(stderr, "%s:%d: Assertion `%s' failed\n", __FILE__, __LINE__, #condition);     \
            sigset_t abortSignal;                                                                  \
            sigemptyset(&abortSignal);                                                             \
            sigaddset(&abortSignal, SIGABRT);                                                      \
            pthread_sigmask(SIG_UNBLOCK, &abortSignal, NULL);                                      \
            abort();                                                                               \
        }                                                                                          \
    } while (0)

/* Semaphores and mutexes are queues for the kernel, and the tests have no other queue */
extern int deletedMutexesNb;
#define traceQUEUE_DELETE(queue) ++deletedMutexesNb

/* This port has no interrupt priority: the tests say that the interrupt may not call the kernel */
extern int isInterruptTooUrgent;
#define portASSERT_IF_INTERRUPT_PRIORITY_INVALID() configASSERT(!isInterruptTooUrgent)

/* For the test that checks that nothing runs just before a task is woken */
#ifdef __cplusplus
extern "C"
#endif
    void PauseBeforeWake(void);
#define traceENTER_xTaskGenericNotify(task, index, value, action, previous) PauseBeforeWake()

/* For the tests that check that nothing is woken */
extern int schedulerSuspensionsNb;
#define traceENTER_vTaskSuspendAll() ++schedulerSuspensionsNb

/*
 * Called in the middle of the creation of a mutex. The sleep is longer than a tick: if the creation
 * is not protected, another task always runs here.
 */
#define traceCREATE_MUTEX(mutex)                                                                   \
    do                                                                                             \
    {                                                                                              \
        configASSERT(xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED);                       \
        usleep(2000);                                                                              \
    } while (0)
