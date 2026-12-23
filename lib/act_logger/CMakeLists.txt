# SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# -----------------------------------------------------------------------------
# act_logger - Logging service library
# -----------------------------------------------------------------------------
# Logging infrastructure providing logger managers, external loggers,
# console output, and helper utilities for consistent logging across modules.
#
# ACT_TEXT chooses how the text of a line is built:
#
#   - std   : with std::format and std::ostringstream, of any length. The default with an OS
#   - fixed : with ETL, in a buffer of fixed size and without heap. The default without an OS
#
# Each engine is a folder of text/, with headers of the same names.
#
# ACT_LOG_MIN_LEVEL is a value of LogsLevel::Enum. Below it nothing is logged, and the calls
# named after a level, as debug(), leave neither code nor text in an optimised binary.
#
# logger.h is the interface for C. Only a program that logs from C links its source, and vsnprintf().
#
# act_logger_console, a library of its own, is the output for stdout and stderr. It is only declared
# where a console exists.
#
# Without an OS, ACT_TEXT cannot be std, and only Logger and what it uses are built.
#
# Dependencies: act_foundation, act_os, act_text with an OS, and etl when ACT_TEXT is fixed
# -----------------------------------------------------------------------------

# Keep the options a project sets as normal variables, even if it asks for an older CMake
cmake_policy(SET CMP0126 NEW)
# Without an OS, std does not build: fixed is then the default
if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
    set(act_logger_default_text fixed)
else()
    set(act_logger_default_text std)
endif()
set(ACT_TEXT ${act_logger_default_text} CACHE STRING "How act_logger builds a text: std or fixed")
set_property(CACHE ACT_TEXT PROPERTY STRINGS std fixed)
set(ACT_LOG_MESSAGE_LENGTH 160 CACHE STRING
    "Characters of a message when ACT_TEXT is fixed, and of a message from C with both")
set(ACT_LOG_MIN_LEVEL TRACE CACHE STRING "The lowest level of act_logger kept in the binary")
set_property(CACHE ACT_LOG_MIN_LEVEL PROPERTY STRINGS TRACE DEBG INFO WARNING ERR FATAL NONE)

if(NOT ACT_TEXT MATCHES "^(std|fixed)$")
    message(FATAL_ERROR "act_logger: ACT_TEXT is '${ACT_TEXT}', it must be std or fixed")
endif()
if(ACT_TEXT STREQUAL "std" AND CMAKE_SYSTEM_NAME STREQUAL "Generic")
    message(FATAL_ERROR "act_logger: ACT_TEXT is 'std', it must be fixed without an OS: std needs "
        "the heap and the exceptions")
endif()
if(NOT ACT_LOG_MIN_LEVEL MATCHES "^(TRACE|DEBG|INFO|WARNING|ERR|FATAL|NONE)$")
    message(FATAL_ERROR "act_logger: ACT_LOG_MIN_LEVEL is '${ACT_LOG_MIN_LEVEL}', it must be "
        "TRACE, DEBG, INFO, WARNING, ERR, FATAL or NONE")
endif()

# -----------------------------------------------------------------------------
# Helper: declare the library with a text engine and a minimum level.
#
#   act_logger_add_library(<name> <engine> <min level>)
# -----------------------------------------------------------------------------
function(act_logger_add_library library_name engine min_level)
    add_library(${library_name} STATIC
        src/default_log_layout.cpp
        src/log_manager.cpp
        src/logger.cpp
        src/logger_log.cpp
        src/logger_stream.cpp
    )

    # Public headers are exposed via include/<module_name>/
    target_include_directories(${library_name}
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/text/${engine}>
        $<INSTALL_INTERFACE:include>
    )

    target_compile_definitions(${library_name}
        PUBLIC
        ACT_LOG_MESSAGE_LENGTH=${ACT_LOG_MESSAGE_LENGTH}
        ACT_LOG_MIN_LEVEL=${min_level}
    )

    # C++20 required
    target_compile_features(${library_name} PUBLIC cxx_std_20)

    # Dependencies
    target_link_libraries(${library_name}
        PUBLIC
        act_foundation
        act_os
    )

    if(engine STREQUAL "fixed")
        target_sources(${library_name} PRIVATE text/fixed/text_writer.cpp)
        target_link_libraries(${library_name} PUBLIC etl::etl)
    endif()
endfunction()

# The unit tests of this repository run both engines, and a minimum level. PROJECT_IS_TOP_LEVEL alone
# is also true in a project that only adds this library.
set(act_logger_is_tested OFF)
if(BUILD_TESTS AND PROJECT_IS_TOP_LEVEL AND PROJECT_NAME STREQUAL "act_cpp_packages"
    AND NOT CMAKE_SYSTEM_NAME STREQUAL "Generic"
)
    set(act_logger_is_tested ON)
endif()

if(NOT TARGET etl::etl AND (ACT_TEXT STREQUAL "fixed" OR act_logger_is_tested))
    if(ACT_TEXT STREQUAL "fixed")
        find_package(etl 20.49 REQUIRED)
    else()
        find_package(etl 20.49 QUIET)
    endif()
    # An installed etl is only visible here, and the directories that link the library need it
    if(TARGET etl::etl)
        get_target_property(etl_is_imported etl::etl IMPORTED)
        if(etl_is_imported)
            set_target_properties(etl::etl PROPERTIES IMPORTED_GLOBAL TRUE)
        endif()
    endif()
endif()

act_logger_add_library(act_logger ${ACT_TEXT} ${ACT_LOG_MIN_LEVEL})
# Not in the libraries of the tests below: act_text links act_logger, so they would have both.
# Nor without an OS: they need the heap and act_text
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
    target_sources(act_logger
        PRIVATE
        # Helpers
        src/helpers/logger_helper.cpp
        src/helpers/multi_external_logger.cpp
        src/helpers/sub_logger_helper.cpp

        # Printers
        src/printers/abs_external_logger.cpp
        src/printers/std_console_logger.cpp

        # Services
        src/services/abs_logger_manager.cpp
        src/services/logger_manager.cpp
    )
    target_link_libraries(act_logger PUBLIC act_text)
endif()

if(act_logger_is_tested)
    act_logger_add_library(act_logger_${ACT_TEXT}_min_info ${ACT_TEXT} INFO)
    if(ACT_TEXT STREQUAL "std")
        if(TARGET etl::etl)
            act_logger_add_library(act_logger_fixed fixed TRACE)
            act_logger_add_library(act_logger_fixed_min_info fixed INFO)
        else()
            message(STATUS
                "etl not found: the tests of act_logger with ACT_TEXT=fixed are skipped")
        endif()
    endif()
endif()

# Install targets
install(TARGETS act_logger DESTINATION lib)
install(
    DIRECTORY
    "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    "${CMAKE_CURRENT_SOURCE_DIR}/text/${ACT_TEXT}/"
    DESTINATION "include"
    FILES_MATCHING
    PATTERN "*.hpp"
    PATTERN "*.h"
)

# -----------------------------------------------------------------------------
# act_logger_console
# -----------------------------------------------------------------------------

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
    add_library(act_logger_console STATIC console/console_log_output.cpp)

    target_include_directories(act_logger_console
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/console/include>
        $<INSTALL_INTERFACE:include>
    )

    target_compile_features(act_logger_console PUBLIC cxx_std_20)

    target_link_libraries(act_logger_console PUBLIC act_logger)

    install(TARGETS act_logger_console DESTINATION lib)
    install(
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/console/include/"
        DESTINATION "include"
        FILES_MATCHING PATTERN "*.hpp"
    )
endif()
