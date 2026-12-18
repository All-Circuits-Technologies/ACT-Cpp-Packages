# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_timer. The directories of the tests of act_os give test_threads.hpp.
set(act_os_tests_dir ${CMAKE_CURRENT_SOURCE_DIR}/../act_os_tests)

# The sources of act_timer, to build it with a port of act_os other than the one of ACT_OS_PORT
get_target_property(act_timer_sources act_timer SOURCES)
list(TRANSFORM act_timer_sources PREPEND ${PROJECT_SOURCE_DIR}/lib/act_timer/)

act_add_unit_test(act_timer_tests
    SOURCES
    test_timer.cpp
    test_timer_manager.cpp
    test_timer_manager_linux.cpp
)
target_include_directories(act_timer_tests PRIVATE ${act_os_tests_dir}/std)

# The Linux tests go through act_timer when it leads to the Linux port, as a library does.
# Otherwise, act_timer is built again for the Linux port.
if(ACT_OS_PORT STREQUAL "act_os_std")
    target_link_libraries(act_timer_tests PRIVATE act_timer)
else()
    add_library(act_timer_std STATIC ${act_timer_sources})
    target_include_directories(act_timer_std PUBLIC ${PROJECT_SOURCE_DIR}/lib/act_timer/include)
    target_link_libraries(act_timer_std PUBLIC act_foundation act_os_std)
    target_link_libraries(act_timer_tests PRIVATE act_timer_std)
endif()

# As for act_os: the configuration of the kernel must be the one of the tests
if(NOT FreeRTOS-Kernel_FOUND OR NOT TARGET act_os_freertos)
    message(STATUS "FreeRTOS-Kernel not found: the FreeRTOS tests of act_timer are skipped")
    return()
endif()

# act_timer with the FreeRTOS port, whatever ACT_OS_PORT is
add_library(act_timer_freertos STATIC ${act_timer_sources})
target_include_directories(act_timer_freertos PUBLIC ${PROJECT_SOURCE_DIR}/lib/act_timer/include)
target_link_libraries(act_timer_freertos PUBLIC act_foundation act_os_freertos)

act_add_unit_test(act_timer_freertos_tests
    SOURCES
    ${act_os_tests_dir}/freertos/fake_interrupt.cpp
    ${act_os_tests_dir}/freertos/kernel_trace.cpp
    ${act_os_tests_dir}/freertos/main.cpp
    test_timer_manager.cpp
    test_timer_manager_freertos.cpp
    LIBS
    act_timer_freertos
)
target_include_directories(act_timer_freertos_tests PRIVATE ${act_os_tests_dir}/freertos)

# The mistakes of the callers, which act_timer and act_os detect
act_add_freertos_mistakes(act_timer_freertos_mistakes
    SOURCES
    freertos/mistakes.cpp
    LIBS
    act_timer_freertos
)
act_add_mistake_test(act_timer_freertos delay_under_1ms timer.cpp "1 ms at least")
act_add_mistake_test(act_timer_freertos delay_over_100_years timer.cpp "100 years at most")
act_add_mistake_test(act_timer_freertos timer_destroyed_in_its_callback abs_timer_manager.cpp
    "not destroyed by its own callback"
)
act_add_mistake_test(act_timer_freertos timer_start_in_interrupt freertos/kernel_state.hpp
    xPortIsInsideInterrupt
)
act_add_mistake_test(act_timer_freertos timer_stop_in_critical_section freertos/kernel_state.hpp
    IsSectionHeldByTask
)
act_add_mistake_test(act_timer_freertos manager_start_in_interrupt freertos_common/thread.cpp
    IsInInterrupt
)
act_add_mistake_test(act_timer_freertos manager_start_twice freertos_common/thread.cpp isStarted)
act_add_mistake_test(act_timer_freertos manager_stop_from_a_callback
    freertos_common/thread.cpp isCurrent)
act_add_mistake_test(act_timer_freertos manager_destroyed_before_its_timer abs_timer_manager.cpp
    "destroyed after its timers"
)
