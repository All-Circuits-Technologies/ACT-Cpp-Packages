# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# -----------------------------------------------------------------------------
# act_os - Services of the operating system
# -----------------------------------------------------------------------------
# Each class is declared once, in include/. A port is a target that gives the native types, in
# act_os_port/, and the body of the methods.
#
#   - act_os          : what a library links, leads to the port named by ACT_OS_PORT
#   - act_os_std      : the port for Linux, declared when ACT_OS_PORT names it, except without
#                       an OS
#   - act_os_freertos : the port for FreeRTOS, declared when the target of its kernel exists
#   - act_os_espidf   : the port for ESP-IDF, declared in a component of an ESP-IDF project
#
# Dependencies: act_foundation, freertos_kernel for act_os_freertos, the components freertos and
# esp_timer for act_os_espidf
# -----------------------------------------------------------------------------

# Keep the ACT_OS_PORT a project sets as a normal variable, even if it asks for an older CMake
cmake_policy(SET CMP0126 NEW)
set(ACT_OS_PORT act_os_std CACHE STRING "Target of the act_os port to use")

add_library(act_os INTERFACE)
target_link_libraries(act_os INTERFACE ${ACT_OS_PORT})

# -----------------------------------------------------------------------------
# Port for Linux
# -----------------------------------------------------------------------------

# The unit tests of this repository run the Linux port whatever ACT_OS_PORT is. BUILD_TESTS alone
# may be the option of a project that only adds this library.
set(act_os_std_needed OFF)
if(ACT_OS_PORT STREQUAL "act_os_std" OR (BUILD_TESTS AND PROJECT_NAME STREQUAL "act_cpp_packages"))
    set(act_os_std_needed ON)
endif()

# A toolchain without an OS has neither threads nor std::mutex. Without the target, a project that
# forgets ACT_OS_PORT gets the error of the check below.
if(act_os_std_needed AND NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
    add_library(act_os_std STATIC
        std/clock.cpp
        std/critical_section.cpp
        std/mutex.cpp
        std/notification.cpp
        std/recursive_mutex.cpp
        std/thread.cpp
    )

    target_include_directories(act_os_std
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/std>
        $<INSTALL_INTERFACE:include>
    )

    # C++20 required
    target_compile_features(act_os_std PUBLIC cxx_std_20)

    find_package(Threads REQUIRED)
    target_link_libraries(act_os_std
        PUBLIC
        act_foundation
        Threads::Threads
    )

    install(TARGETS act_os_std DESTINATION lib)
    install(
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/std/"
        DESTINATION "include"
        FILES_MATCHING PATTERN "*.hpp"
    )
endif()

# -----------------------------------------------------------------------------
# Ports for FreeRTOS
# -----------------------------------------------------------------------------
# What the kernel API makes the same is in freertos_common/. Each port gives in its own directory
# the headers that the shared code includes, kernel_state.hpp and act_os_port/kernel.hpp among them:
# the directory of a shared source holds none of them, so the include path of the port finds them.

set(act_os_freertos_common_sources
    ${CMAKE_CURRENT_SOURCE_DIR}/freertos_common/mutex.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/freertos_common/notification.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/freertos_common/recursive_mutex.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/freertos_common/thread.cpp
)

# The name the official kernel gives to its target. The project brings it, with its configuration
if(TARGET freertos_kernel)
    # Only built for a target that links it: the configuration of the kernel may not suit it in a
    # project that uses another port
    add_library(act_os_freertos STATIC EXCLUDE_FROM_ALL
        ${act_os_freertos_common_sources}
        freertos/clock.cpp
        freertos/critical_section.cpp
    )

    # Not installed: its headers would overwrite those of act_os_std
    target_include_directories(act_os_freertos
        PUBLIC
        include
        freertos
        freertos_common
    )

    # C++20 required
    target_compile_features(act_os_freertos PUBLIC cxx_std_20)

    target_link_libraries(act_os_freertos
        PUBLIC
        act_foundation
        freertos_kernel
    )
endif()

# The targets that ESP-IDF gives its components, in a project that idf.py builds
if(TARGET idf::freertos AND TARGET idf::esp_timer)
    # Only built for a target that links it, as the one above
    add_library(act_os_espidf STATIC EXCLUDE_FROM_ALL
        ${act_os_freertos_common_sources}
        espidf/clock.cpp
        espidf/critical_section.cpp
    )

    # Not installed, as the one above
    target_include_directories(act_os_espidf
        PUBLIC
        include
        espidf
        freertos_common
    )

    # C++20 required
    target_compile_features(act_os_espidf PUBLIC cxx_std_20)

    target_link_libraries(act_os_espidf
        PUBLIC
        act_foundation
        idf::freertos
        idf::esp_timer
    )
endif()

# -----------------------------------------------------------------------------
# Check of the port
# -----------------------------------------------------------------------------
# An unknown name would be taken for a system library, and only fail at link time. The check runs at
# the end of the configuration, since a project may declare its port after this library. It reads
# the target, as ACT_OS_PORT may be a variable of a directory that is not the top one.
function(act_os_check_port)
    get_target_property(port act_os INTERFACE_LINK_LIBRARIES)
    if(NOT port)
        message(FATAL_ERROR "act_os: ACT_OS_PORT is empty, it must name a CMake target")
    elseif(NOT TARGET "${port}")
        message(FATAL_ERROR "act_os: ACT_OS_PORT names '${port}', which is not a CMake target")
    endif()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL act_os_check_port)

# Install the headers shared by the ports
install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    DESTINATION "include"
    FILES_MATCHING PATTERN "*.hpp"
)
