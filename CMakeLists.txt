# SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# =============================================================================
# ACT C++ Packages - Root CMakeLists.txt
# =============================================================================
#
# Modular C++ library collection:
#
#   - ao         : Active object, a thread with its queue of messages
#   - db_core    : Core database management classes
#   - foundation : Base classes and design patterns (no dependencies)
#   - num        : Numeric utilities for float, double and integer values (no dependencies)
#   - os         : Services of the operating system, with a port per OS
#   - stream     : Event and state streams, without heap
#   - timer      : Calls after a delay or every period, without heap
#   - logger     : Logging infrastructure and services
#   - threading  : Threading utilities and synchronization
#   - text       : String and text processing utilities
#   - files      : File system operations and utilities
#   - time       : Date, time, and timing utilities
#   - system     : System-level utilities (critical sections, system management)
#   - sqlite     : SQLite database management layer
#   - linux_io   : Linux-specific I/O (GPIO, LEDs)
#   - property   : Engine-agnostic persistent configuration store
#   - property_sqlite : SQLite backed property store
#
# =============================================================================

cmake_minimum_required(VERSION 3.23)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(act_cpp_packages
    VERSION 1.0.0
    DESCRIPTION "ACT C++ modular library packages"
    LANGUAGES CXX
)

# -----------------------------------------------------------------------------
# Build Options
# -----------------------------------------------------------------------------

option(BUILD_DEMOS "Build demo applications" OFF)
option(BUILD_TESTS "Build tests" OFF)

# -----------------------------------------------------------------------------
# Dependencies of the tests
# -----------------------------------------------------------------------------
# act_os declares its FreeRTOS port when the target of the kernel exists, so before the libraries.
# A project that includes this one brings its own kernel.

if(BUILD_TESTS AND PROJECT_IS_TOP_LEVEL)
    find_package(FreeRTOS-Kernel QUIET)
endif()

# -----------------------------------------------------------------------------
# Library Modules
#-----------------------------------------------------------------------------
# Modules are listed alphabetically for simplicity.
# -----------------------------------------------------------------------------

if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
    # The libraries that work without an OS, or have a port for FreeRTOS
    add_subdirectory(lib/act_ao)
    add_subdirectory(lib/act_foundation)
    add_subdirectory(lib/act_os)
    add_subdirectory(lib/act_stream)
    add_subdirectory(lib/act_timer)
else()
    add_subdirectory(lib/act_ao)
    add_subdirectory(lib/act_archive)
    add_subdirectory(lib/act_db_core)
    add_subdirectory(lib/act_files)
    add_subdirectory(lib/act_foundation)
    add_subdirectory(lib/act_linux_io)
    add_subdirectory(lib/act_logger)
    add_subdirectory(lib/act_num)
    add_subdirectory(lib/act_os)
    add_subdirectory(lib/act_property_core)
    add_subdirectory(lib/act_property_sqlite)
    add_subdirectory(lib/act_db_sqlite)
    add_subdirectory(lib/act_stream)
    add_subdirectory(lib/act_system)
    add_subdirectory(lib/act_text)
    add_subdirectory(lib/act_threading)
    add_subdirectory(lib/act_time)
    add_subdirectory(lib/act_timer)
endif()

# -----------------------------------------------------------------------------
# Demo Applications (TODO)
# -----------------------------------------------------------------------------
# apps/
#   <demo_name>/
#     CMakeLists.txt
#     main.cpp

if(BUILD_DEMOS)
    message(STATUS "Demo applications not yet implemented")
    # add_subdirectory(apps)
endif()

# -----------------------------------------------------------------------------
# Tests
# -----------------------------------------------------------------------------
# tests/
#   <module>_tests/
#     CMakeLists.txt
#     test_*.cpp
#   embedded/
#     CMakeLists.txt
#     <image>.cpp

if(BUILD_TESTS)
    enable_testing()
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
        add_subdirectory(tests)
    elseif(PROJECT_IS_TOP_LEVEL)
        # The images need the kernel and the configuration of this project
        add_subdirectory(tests/embedded)
    endif()
endif()
