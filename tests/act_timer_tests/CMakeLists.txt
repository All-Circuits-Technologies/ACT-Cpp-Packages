# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_timer. The directories of the tests of act_os give test_threads.hpp.
set(act_os_tests_dir ${CMAKE_CURRENT_SOURCE_DIR}/../act_os_tests)

# The sources of act_timer, to build it with a port of act_os other than the one of ACT_OS_PORT
get_target_property(act_timer_sources act_timer SOURCES)
list(TRANSFORM act_timer_sources PREPEND ${PROJECT_SOURCE_DIR}/lib/act_timer/)

act_add_unit_test(act_timer_tests
    SOURCES
    test_timer.cpp
)
target_include_directories(act_timer_tests PRIVATE ${act_os_tests_dir}/std)

# The Linux tests go through act_timer when it leads to the Linux port, as a library does.
# Otherwise, act_timer is built again for the Linux port.
if(ACT_OS_PORT STREQUAL "act_os_std")
    target_link_libraries(act_timer_tests PRIVATE act_timer)
else()
    add_library(act_timer_std STATIC ${act_timer_sources})
    target_include_directories(act_timer_std PUBLIC ${PROJECT_SOURCE_DIR}/lib/act_timer/include)
    target_link_libraries(act_timer_std PUBLIC act_foundation act_os_std)
    target_link_libraries(act_timer_tests PRIVATE act_timer_std)
endif()
