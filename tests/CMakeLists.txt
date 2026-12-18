# SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# =============================================================================
# Unit tests
# =============================================================================
# GoogleTest-based unit tests of the libraries, discovered by CTest. Each library has its own
# directory, `<module>_tests/`, which builds one test executable from its `test_*.cpp` files.
#
# Build and run them with the `dev` presets:
#
#   cmake --preset dev && cmake --build --preset dev && ctest --preset dev
# =============================================================================

# Resolved through the fetch dependency provider with the presets, on the system otherwise (see
# cmake/dependencies/fetch_provider.cmake).
find_package(GTest REQUIRED)

include(GoogleTest)

# Discover tests at `ctest` time rather than at build time (the default POST_BUILD mode runs the
# freshly-built test binary to enumerate cases, which cannot work when cross-compiling). PRE_TEST
# keeps the build host-agnostic and defers enumeration to test time.
set(CMAKE_GTEST_DISCOVER_TESTS_DISCOVERY_MODE PRE_TEST)

# -----------------------------------------------------------------------------
# Helper: declare a unit test executable and register it with CTest.
#
#   act_add_unit_test(<name> SOURCES <src>... LIBS <lib>...)
#
# Every test links GTest::gmock_main, so no test needs its own main() and GoogleMock is available.
# Its test cases are named `<name>.<Suite>.<Test>` in CTest.
# -----------------------------------------------------------------------------
function(act_add_unit_test test_name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})

    add_executable(${test_name} ${ARG_SOURCES})
    target_link_libraries(${test_name}
        PRIVATE
        GTest::gmock_main
        ${ARG_LIBS}
    )
    # The prefix groups the test cases by executable, so `ctest -R <module>` selects one library
    gtest_discover_tests(${test_name} TEST_PREFIX "${test_name}.")
endfunction()

# -----------------------------------------------------------------------------
# Helpers: declare a program that makes mistakes under FreeRTOS, then a test for each of them.
#
#   act_add_freertos_mistakes(<prefix>_mistakes SOURCES <src>... LIBS <lib>...)
#   act_add_mistake_test(<prefix> <mistake> <source> [<text>])
#
# The program runs once per mistake, since the assertion stops it. The assertion must be the one of
# the given source of a library, and hold the text, if any. Without it, some mistakes wait for ever.
# -----------------------------------------------------------------------------
function(act_add_freertos_mistakes program)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})

    set(freertos_dir ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/act_os_tests/freertos)
    add_executable(${program}
        ${ARG_SOURCES}
        ${freertos_dir}/fake_interrupt.cpp
        ${freertos_dir}/kernel_trace.cpp
        ${freertos_dir}/mistakes_main.cpp
    )
    target_include_directories(${program} PRIVATE ${freertos_dir})
    target_link_libraries(${program} PRIVATE ${ARG_LIBS})
endfunction()

function(act_add_mistake_test prefix mistake source)
    string(REPLACE "." "\\." source_regex "${source}")
    add_test(NAME ${prefix}_${mistake} COMMAND ${prefix}_mistakes ${mistake})
    set_tests_properties(${prefix}_${mistake} PROPERTIES
        PASS_REGULAR_EXPRESSION "${source_regex}:[0-9]+: Assertion.*${ARGN}"
        TIMEOUT 10
    )
endfunction()

# -----------------------------------------------------------------------------
# Helper: check that a source builds, but not with the mistakes that its macros make, and that the
# compiler then prints what to do.
#
#   act_add_refusal_tests(<name> SOURCE <src> LIBS <lib>... MISTAKES <macro> <text>...)
#
# Each mistake is a target that only its test builds, named `<name>_<macro>`.
# -----------------------------------------------------------------------------
function(act_add_refusal_tests test_name)
    cmake_parse_arguments(ARG "" "SOURCE" "LIBS;MISTAKES" ${ARGN})

    add_library(${test_name}_none OBJECT ${ARG_SOURCE})
    target_link_libraries(${test_name}_none PRIVATE ${ARG_LIBS})

    while(ARG_MISTAKES)
        list(POP_FRONT ARG_MISTAKES macro text)
        set(target ${test_name}_${macro})
        add_library(${target} OBJECT EXCLUDE_FROM_ALL ${ARG_SOURCE})
        target_compile_definitions(${target} PRIVATE ${macro})
        target_link_libraries(${target} PRIVATE ${ARG_LIBS})

        add_test(NAME ${target}
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config $<CONFIG> --target ${target}
        )
        string(REPLACE "." "\\." text_regex "${text}")
        set_tests_properties(${target} PROPERTIES
            PASS_REGULAR_EXPRESSION "${text_regex}"
            # Two builds in the same directory would disturb each other
            RESOURCE_LOCK act_build_directory
        )
    endwhile()
endfunction()

# -----------------------------------------------------------------------------
# Tests
# -----------------------------------------------------------------------------
# Modules are listed alphabetically for simplicity.
# -----------------------------------------------------------------------------
add_subdirectory(common)

add_subdirectory(act_ao_tests)
add_subdirectory(act_archive_tests)
add_subdirectory(act_db_core_tests)
add_subdirectory(act_db_sqlite_tests)
add_subdirectory(act_files_tests)
add_subdirectory(act_foundation_tests)
add_subdirectory(act_linux_io_tests)
add_subdirectory(act_logger_tests)
add_subdirectory(act_num_tests)
add_subdirectory(act_os_tests)
add_subdirectory(act_property_core_tests)
add_subdirectory(act_property_sqlite_tests)
add_subdirectory(act_stream_tests)
add_subdirectory(act_system_tests)
add_subdirectory(act_text_tests)
add_subdirectory(act_threading_tests)
add_subdirectory(act_time_tests)
add_subdirectory(act_timer_tests)
