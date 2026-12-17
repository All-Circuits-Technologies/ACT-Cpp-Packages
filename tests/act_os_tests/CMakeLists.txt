# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_os. Each port has its own directory, which gives test_threads.hpp.
# The PC tests go through act_os when it leads to the PC port, as a library does.
if(ACT_OS_PORT STREQUAL "act_os_std")
    set(pc_port act_os)
else()
    set(pc_port act_os_std)
endif()

act_add_unit_test(act_os_tests
    SOURCES
    test_mutex.cpp
    LIBS
    ${pc_port}
)
target_include_directories(act_os_tests PRIVATE std)

# The FreeRTOS tests run the kernel on the PC
if(NOT FreeRTOS-Kernel_FOUND)
    message(STATUS "FreeRTOS-Kernel not found: the FreeRTOS tests of act_os are skipped")
    return()
endif()

act_add_unit_test(act_os_freertos_tests
    SOURCES
    freertos/main.cpp
    test_mutex.cpp
    test_mutex_freertos.cpp
    LIBS
    act_os_freertos
)
target_include_directories(act_os_freertos_tests PRIVATE freertos)

# A program of its own, since the assertion stops it
add_executable(act_os_freertos_double_lock freertos/double_lock.cpp)
target_link_libraries(act_os_freertos_double_lock PRIVATE act_os_freertos)
add_test(NAME act_os_freertos_double_lock COMMAND act_os_freertos_double_lock)
# The assertion must be the one of the port: without it, the task waits for ever
set_tests_properties(act_os_freertos_double_lock PROPERTIES
    PASS_REGULAR_EXPRESSION "freertos/mutex\\.cpp:[0-9]+: Assertion"
    TIMEOUT 10
)
