# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_os. Each port has its own directory, which gives test_threads.hpp.
# The Linux tests go through act_os when it leads to the Linux port, as a library does.
if(ACT_OS_PORT STREQUAL "act_os_std")
    set(linux_port act_os)
else()
    set(linux_port act_os_std)
endif()

act_add_unit_test(act_os_tests
    SOURCES
    test_assert.cpp
    test_assert_linux.cpp
    test_clock.cpp
    test_critical_section.cpp
    test_critical_section_linux.cpp
    test_mutex.cpp
    test_mutex_linux.cpp
    test_notification.cpp
    test_recursive_mutex.cpp
    test_thread.cpp
    test_thread_linux.cpp
    LIBS
    ${linux_port}
)
target_include_directories(act_os_tests PRIVATE std)

# The FreeRTOS tests run the kernel on the PC, with their own configuration: a kernel that comes from
# a project including this one does not fit
if(NOT FreeRTOS-Kernel_FOUND OR NOT TARGET act_os_freertos)
    message(STATUS "FreeRTOS-Kernel not found: the FreeRTOS tests of act_os are skipped")
    return()
endif()

act_add_unit_test(act_os_freertos_tests
    SOURCES
    early_mutexes.cpp
    freertos/fake_interrupt.cpp
    freertos/main.cpp
    freertos/kernel_trace.cpp
    test_assert.cpp
    test_clock.cpp
    test_clock_freertos.cpp
    test_critical_section.cpp
    test_critical_section_freertos.cpp
    test_mutex.cpp
    test_mutex_freertos.cpp
    test_notification.cpp
    test_notification_freertos.cpp
    test_recursive_mutex.cpp
    test_recursive_mutex_freertos.cpp
    test_thread.cpp
    test_thread_freertos.cpp
    test_tick_count_freertos.cpp
    LIBS
    act_os_freertos
)
target_include_directories(act_os_freertos_tests PRIVATE freertos)

# The mistakes of the callers
act_add_freertos_mistakes(act_os_freertos_mistakes
    SOURCES
    freertos/mistakes.cpp
    LIBS
    act_os_freertos
)
foreach(mistake IN ITEMS double_lock double_unlock unlock_never_locked)
    act_add_mistake_test(act_os_freertos ${mistake} freertos_common/mutex.cpp)
endforeach()
act_add_mistake_test(act_os_freertos assert_fails freertos/mistakes.cpp "an assertion of the port")
act_add_mistake_test(act_os_freertos lock_in_interrupt kernel_state.hpp xPortIsInsideInterrupt)
act_add_mistake_test(act_os_freertos try_lock_in_interrupt
    kernel_state.hpp xPortIsInsideInterrupt)
act_add_mistake_test(act_os_freertos lock_in_critical_section
    kernel_state.hpp IsSectionHeldByTask)
act_add_mistake_test(act_os_freertos recursive_lock_in_critical_section
    kernel_state.hpp IsSectionHeldByTask)
foreach(mistake IN ITEMS
    recursive_unlock_too_many
    recursive_unlock_never_locked
    recursive_unlock_by_another
)
    act_add_mistake_test(act_os_freertos ${mistake} freertos_common/recursive_mutex.cpp)
endforeach()
foreach(mistake IN ITEMS
    critical_section_in_too_urgent_interrupt
    critical_section_twice
    critical_section_unlock_never_locked
)
    act_add_mistake_test(act_os_freertos ${mistake} freertos/critical_section.cpp)
endforeach()
foreach(mistake IN ITEMS
    notification_two_wait
    notification_wait_before_the_scheduler
    notification_wait_in_interrupt
)
    act_add_mistake_test(act_os_freertos ${mistake} freertos_common/notification.cpp)
endforeach()
act_add_mistake_test(act_os_freertos thread_join_before_the_scheduler
    freertos_common/notification.cpp)
act_add_mistake_test(act_os_freertos thread_join_by_two_tasks
    freertos_common/thread.cpp isTheOnlyJoin)
act_add_mistake_test(act_os_freertos thread_join_itself freertos_common/thread.cpp isCurrent)
act_add_mistake_test(act_os_freertos thread_join_never_started freertos_common/thread.cpp isStarted)
act_add_mistake_test(act_os_freertos thread_priority_of_idle
    freertos_common/thread.cpp tskIDLE_PRIORITY)
act_add_mistake_test(act_os_freertos thread_priority_too_high
    freertos_common/thread.cpp configMAX_PRIORITIES)
act_add_mistake_test(act_os_freertos thread_stack_too_small
    freertos_common/thread.cpp configMINIMAL_STACK_SIZE)
act_add_mistake_test(act_os_freertos thread_start_in_interrupt
    freertos_common/thread.cpp IsInInterrupt)
act_add_mistake_test(act_os_freertos thread_start_twice freertos_common/thread.cpp isStarted)

act_add_refusal_tests(act_os_freertos_refusal
    SOURCE
    freertos/refusals.cpp
    LIBS
    act_os_freertos
    MISTAKES
    WITHOUT_PRIORITY "ThreadConfig needs its .priority"
    WITHOUT_STACK "ThreadConfig needs its .stack"
    WITH_TWO_CORES "act_os runs on one core: set configNUMBER_OF_CORES to 1"
    WITH_TWO_POINTERS "a thread callback holds one pointer at most"
)
