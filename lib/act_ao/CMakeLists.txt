# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# -----------------------------------------------------------------------------
# act_ao - Active object
# -----------------------------------------------------------------------------
# An object with its own thread, which handles the messages that the others post. Headers only, on
# Linux and on a microcontroller.
#
# Dependencies: act_foundation, act_os
# -----------------------------------------------------------------------------

add_library(act_ao INTERFACE)

target_include_directories(act_ao
    INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# C++20 required
target_compile_features(act_ao INTERFACE cxx_std_20)

target_link_libraries(act_ao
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
