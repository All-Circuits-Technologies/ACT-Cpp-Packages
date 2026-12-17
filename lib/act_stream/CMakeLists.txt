# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# -----------------------------------------------------------------------------
# act_stream - Event and state streams
# -----------------------------------------------------------------------------
# A component emits values, and others subscribe to them without being known. Headers only, without
# heap, on Linux and on a microcontroller.
#
# Dependencies: act_foundation, act_os
# -----------------------------------------------------------------------------

add_library(act_stream INTERFACE)

target_include_directories(act_stream
    INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# C++20 required
target_compile_features(act_stream INTERFACE cxx_std_20)

target_link_libraries(act_stream
    INTERFACE
    act_foundation
    act_os
)

# Install the headers
install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    DESTINATION "include"
    FILES_MATCHING PATTERN "*.hpp"
)
