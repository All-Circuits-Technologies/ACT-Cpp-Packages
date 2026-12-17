# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_os. Each port has its own directory, which gives test_threads.hpp.
act_add_unit_test(act_os_tests
    SOURCES
    test_mutex.cpp
    LIBS
    act_os_std
)
target_include_directories(act_os_tests PRIVATE std)
