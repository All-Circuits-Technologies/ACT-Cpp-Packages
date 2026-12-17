# SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Unit tests of act_logger; the external logger is replaced by a capturing test double, except for
# the console printers whose output is captured. The text engine is the one of ACT_TEXT.
act_add_unit_test(act_logger_tests
    SOURCES
    test_abs_external_logger.cpp
    test_abs_logger_manager.cpp
    test_console_log_output.cpp
    test_log_levels.cpp
    test_log_manager.cpp
    test_logger.cpp
    test_logger_${ACT_TEXT}.cpp
    test_logger_calls.cpp
    test_logger_helper.cpp
    test_logger_manager.cpp
    test_multi_external_logger.cpp
    test_std_console_logger.cpp
    test_sub_logger_helper.cpp
    test_text.cpp
    test_text_${ACT_TEXT}.cpp
    LIBS
    act_logger
    act_logger_console
)

# The same tests with the engine for a microcontroller, when act_logger has the other one
if(TARGET act_logger_fixed)
    act_add_unit_test(act_logger_fixed_tests
        SOURCES
        test_log_levels.cpp
        test_log_manager.cpp
        test_logger.cpp
        test_logger_calls.cpp
        test_logger_fixed.cpp
        test_text.cpp
        test_text_fixed.cpp
        LIBS
        act_logger_fixed
    )
endif()

# act_logger built with the minimum level INFO, with each engine. The tests of the engines run again:
# a stream below the minimum must build with the same code.
foreach(engine IN ITEMS std fixed)
    if(TARGET act_logger_${engine}_min_info)
        act_add_unit_test(act_logger_${engine}_min_info_tests
            SOURCES
            test_logger_${engine}.cpp
            test_min_level.cpp
            LIBS
            act_logger_${engine}_min_info
        )
    endif()
endforeach()
