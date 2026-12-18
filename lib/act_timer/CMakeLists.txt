# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# -----------------------------------------------------------------------------
# act_timer - Timers
# -----------------------------------------------------------------------------
# Calls later, once after a delay or every period, in the thread of a manager, on Linux and on a
# microcontroller, without heap. A manager without thread runs them in the tests.
#
# Dependencies: act_foundation, act_os
# -----------------------------------------------------------------------------

add_library(act_timer STATIC
    src/abs_timer_manager.cpp
    src/manual_timer_manager.cpp
    src/timer.cpp
    src/timer_manager.cpp
)

target_include_directories(act_timer
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# C++20 required
target_compile_features(act_timer PUBLIC cxx_std_20)

target_link_libraries(act_timer
    PUBLIC
    act_foundation
    act_os
)

install(TARGETS act_timer DESTINATION lib)
install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    DESTINATION "include"
    FILES_MATCHING PATTERN "*.hpp"
)
