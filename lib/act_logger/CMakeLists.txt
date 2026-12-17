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
#   - std   : with std::format and std::ostringstream, of any length. The default
#   - fixed : with ETL, in a buffer of fixed size and without heap
#
# Each engine is a folder of text/, with headers of the same names.
#
# Dependencies: act_foundation, act_os, act_text, and etl when ACT_TEXT is fixed
# -----------------------------------------------------------------------------

# Keep the options a project sets as normal variables, even if it asks for an older CMake
cmake_policy(SET CMP0126 NEW)
set(ACT_TEXT std CACHE STRING "How act_logger builds a text: std or fixed")
set_property(CACHE ACT_TEXT PROPERTY STRINGS std fixed)
set(ACT_LOG_MESSAGE_LENGTH 160 CACHE STRING "Characters of a message when ACT_TEXT is fixed")

if(NOT ACT_TEXT MATCHES "^(std|fixed)$")
    message(FATAL_ERROR "act_logger: ACT_TEXT is '${ACT_TEXT}', it must be std or fixed")
endif()

# -----------------------------------------------------------------------------
# Helper: declare the library with a text engine.
#
#   act_logger_add_library(<name> <engine>)
# -----------------------------------------------------------------------------
function(act_logger_add_library library_name engine)
    add_library(${library_name} STATIC
        src/default_log_layout.cpp
        src/log_manager.cpp
        src/logger.cpp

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
    )

    # C++20 required
    target_compile_features(${library_name} PUBLIC cxx_std_20)

    # Dependencies
    target_link_libraries(${library_name}
        PUBLIC
        act_foundation
        act_os
        act_text
    )

    if(engine STREQUAL "fixed")
        target_sources(${library_name} PRIVATE text/fixed/text_writer.cpp)
        target_link_libraries(${library_name} PUBLIC etl::etl)
    endif()
endfunction()

# The unit tests of this repository run both engines. PROJECT_IS_TOP_LEVEL alone is also true in a
# project that only adds this library.
set(act_logger_fixed_needed OFF)
if(ACT_TEXT STREQUAL "std" AND BUILD_TESTS
    AND PROJECT_IS_TOP_LEVEL AND PROJECT_NAME STREQUAL "act_cpp_packages")
    set(act_logger_fixed_needed ON)
endif()

if(NOT TARGET etl::etl AND (ACT_TEXT STREQUAL "fixed" OR act_logger_fixed_needed))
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

act_logger_add_library(act_logger ${ACT_TEXT})
if(act_logger_fixed_needed)
    if(TARGET etl::etl)
        act_logger_add_library(act_logger_fixed fixed)
    else()
        message(STATUS "etl not found: the tests of act_logger with ACT_TEXT=fixed are skipped")
    endif()
endif()

# Install targets
install(TARGETS act_logger DESTINATION lib)
install(
    DIRECTORY
    "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    "${CMAKE_CURRENT_SOURCE_DIR}/text/${ACT_TEXT}/"
    DESTINATION "include"
    FILES_MATCHING PATTERN "*.hpp"
)
