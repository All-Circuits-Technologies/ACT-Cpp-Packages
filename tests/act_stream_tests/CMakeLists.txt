# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_stream, on both ports of act_os. The directories of the tests of act_os give
# test_threads.hpp.
set(act_os_tests_dir ${CMAKE_CURRENT_SOURCE_DIR}/../act_os_tests)

# The tests that run on every port
set(common_sources
    test_state_stream.cpp
    test_state_stream_threads.cpp
    test_stream.cpp
    test_stream_callback.cpp
    test_stream_model.cpp
    test_stream_threads.cpp
)

# The Linux tests go through act_stream when it leads to the Linux port, as a library does.
# Otherwise, the headers are found by their path, since act_stream would bring the other port.
act_add_unit_test(act_stream_tests
    SOURCES
    ${common_sources}
    test_state_stream_text.cpp
    test_stream_assert.cpp
)
target_include_directories(act_stream_tests PRIVATE ${act_os_tests_dir}/std)
if(ACT_OS_PORT STREQUAL "act_os_std")
    target_link_libraries(act_stream_tests PRIVATE act_stream)
else()
    target_link_libraries(act_stream_tests PRIVATE act_foundation act_os_std)
    target_include_directories(act_stream_tests PRIVATE ${PROJECT_SOURCE_DIR}/lib/act_stream/include)
endif()

# As for act_os: the configuration of the kernel must be the one of the tests
if(NOT FreeRTOS-Kernel_FOUND OR NOT TARGET act_os_freertos)
    message(STATUS "FreeRTOS-Kernel not found: the FreeRTOS tests of act_stream are skipped")
    return()
endif()

act_add_unit_test(act_stream_freertos_tests
    SOURCES
    ${common_sources}
    ${act_os_tests_dir}/freertos/fake_interrupt.cpp
    ${act_os_tests_dir}/freertos/main.cpp
    ${act_os_tests_dir}/freertos/kernel_trace.cpp
    test_stream_freertos.cpp
    LIBS
    act_foundation
    act_os_freertos
)
target_include_directories(act_stream_freertos_tests
    PRIVATE
    ${act_os_tests_dir}/freertos
    ${PROJECT_SOURCE_DIR}/lib/act_stream/include
)
