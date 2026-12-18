# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_ao, on both ports of act_os. The directories of the tests of act_os give
# test_threads.hpp. limited/ and unlimited/ give tested_object.hpp, the objects of
# test_active_object.cpp.
set(act_os_tests_dir ${CMAKE_CURRENT_SOURCE_DIR}/../act_os_tests)

act_add_unit_test(act_ao_tests
    SOURCES
    test_active_object.cpp
    test_active_object_linux.cpp
    test_manual_active_object.cpp
)
target_include_directories(act_ao_tests PRIVATE limited)

act_add_unit_test(act_ao_unlimited_tests
    SOURCES
    test_active_object.cpp
)
target_include_directories(act_ao_unlimited_tests PRIVATE unlimited)

# The Linux tests go through act_ao when it leads to the Linux port, as a library does. Otherwise,
# the headers are found by their path, since act_ao would bring the other port.
foreach(target IN ITEMS act_ao_tests act_ao_unlimited_tests)
    target_include_directories(${target} PRIVATE ${act_os_tests_dir}/std)
    if(ACT_OS_PORT STREQUAL "act_os_std")
        target_link_libraries(${target} PRIVATE act_ao)
    else()
        target_link_libraries(${target} PRIVATE act_foundation act_os_std)
        target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/lib/act_ao/include)
    endif()
endforeach()

# As for act_os: the configuration of the kernel must be the one of the tests
if(NOT FreeRTOS-Kernel_FOUND OR NOT TARGET act_os_freertos)
    message(STATUS "FreeRTOS-Kernel not found: the FreeRTOS tests of act_ao are skipped")
    return()
endif()

# act_ao with the FreeRTOS port, whatever ACT_OS_PORT is
add_library(act_ao_freertos INTERFACE)
target_include_directories(act_ao_freertos INTERFACE ${PROJECT_SOURCE_DIR}/lib/act_ao/include)
target_link_libraries(act_ao_freertos INTERFACE act_foundation act_os_freertos)

act_add_unit_test(act_ao_freertos_tests
    SOURCES
    ${act_os_tests_dir}/freertos/fake_interrupt.cpp
    ${act_os_tests_dir}/freertos/kernel_trace.cpp
    ${act_os_tests_dir}/freertos/main.cpp
    test_active_object.cpp
    test_active_object_freertos.cpp
    LIBS
    act_ao_freertos
)
target_include_directories(act_ao_freertos_tests PRIVATE limited ${act_os_tests_dir}/freertos)

# The mistakes of the callers, which the port of act_os detects
act_add_freertos_mistakes(act_ao_freertos_mistakes
    SOURCES
    freertos/mistakes.cpp
    LIBS
    act_ao_freertos
)
act_add_mistake_test(act_ao_freertos start_in_interrupt freertos_common/thread.cpp IsInInterrupt)
act_add_mistake_test(act_ao_freertos start_twice freertos_common/thread.cpp isStarted)
act_add_mistake_test(act_ao_freertos stop_before_the_scheduler freertos_common/notification.cpp)
act_add_mistake_test(act_ao_freertos stop_by_two_tasks freertos_common/thread.cpp isTheOnlyJoin)
act_add_mistake_test(act_ao_freertos stop_from_the_handler freertos_common/thread.cpp isCurrent)

act_add_refusal_tests(act_ao_freertos_refusal
    SOURCE
    freertos/refusals.cpp
    LIBS
    act_ao_freertos
    MISTAKES
    WITHOUT_CAPACITY "rather than a HeapActiveObject"
    WITHOUT_CONFIG "ThreadConfig needs its .stack"
    WITH_A_STRING "keep the data elsewhere and post a number"
    WITH_TWO_POINTERS "an active object callback holds one pointer at most"
)
