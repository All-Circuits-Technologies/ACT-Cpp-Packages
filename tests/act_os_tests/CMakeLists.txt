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
    test_mutex.cpp
    test_mutex_linux.cpp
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
    freertos/main.cpp
    freertos/mutex_trace.cpp
    test_mutex.cpp
    test_mutex_freertos.cpp
    LIBS
    act_os_freertos
)
target_include_directories(act_os_freertos_tests PRIVATE freertos)

# A program of its own, run once per mistake, since the assertion stops it
add_executable(act_os_freertos_mistakes
    freertos/mistakes.cpp
    freertos/mutex_trace.cpp
)
target_link_libraries(act_os_freertos_mistakes PRIVATE act_os_freertos)
foreach(mistake IN ITEMS double_lock double_unlock unlock_never_locked)
    add_test(NAME act_os_freertos_${mistake} COMMAND act_os_freertos_mistakes ${mistake})
    # The assertion must be the one of the port. Without it, a double lock waits for ever
    set_tests_properties(act_os_freertos_${mistake} PROPERTIES
        PASS_REGULAR_EXPRESSION "freertos/mutex\\.cpp:[0-9]+: Assertion"
        TIMEOUT 10
    )
endforeach()
