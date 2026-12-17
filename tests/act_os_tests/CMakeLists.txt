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
