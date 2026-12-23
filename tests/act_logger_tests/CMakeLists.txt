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

# The lines of a component in C, with each engine and each minimum level. The project is in C++ only
enable_language(C)
set_source_files_properties(c_calls.c c_wrong_format.c PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic;-Werror"
)
foreach(test_name IN ITEMS
    act_logger_tests
    act_logger_fixed_tests
    act_logger_std_min_info_tests
    act_logger_fixed_min_info_tests
)
    if(TARGET ${test_name})
        target_sources(${test_name} PRIVATE c_calls.c test_logger_c.cpp)
        set_target_properties(${test_name} PROPERTIES
            C_STANDARD 11
            C_STANDARD_REQUIRED ON
            C_EXTENSIONS OFF
        )
    endif()
endforeach()

# The debug line of c_calls.c, below the minimum level, even without optimisation
foreach(engine IN ITEMS std fixed)
    if(TARGET act_logger_${engine}_min_info_tests)
        add_test(NAME act_logger_${engine}_min_info_has_no_dropped_line
            COMMAND ${CMAKE_COMMAND}
                -D IMAGE=$<TARGET_FILE:act_logger_${engine}_min_info_tests>
                -D OBJCOPY=${CMAKE_OBJCOPY}
                -D "KEPT=KEPT in C"
                -D "DROPPED=DROPPED in C"
                -P ${PROJECT_SOURCE_DIR}/tests/embedded/check_dropped.cmake
        )
    endif()
endforeach()

# The format of such a line is still checked: only its test builds this target, which must fail
if(TARGET act_logger_${ACT_TEXT}_min_info)
    add_library(act_logger_c_wrong_format OBJECT EXCLUDE_FROM_ALL c_wrong_format.c)
    target_link_libraries(act_logger_c_wrong_format PRIVATE act_logger_${ACT_TEXT}_min_info)
    add_test(NAME act_logger_c_wrong_format
        COMMAND ${CMAKE_COMMAND}
            --build ${CMAKE_BINARY_DIR} --config $<CONFIG> --target act_logger_c_wrong_format
    )
    set_tests_properties(act_logger_c_wrong_format PROPERTIES
        # From GCC, then from Clang: -Werror=format= and -Werror,-Wformat
        PASS_REGULAR_EXPRESSION "Werror[=,W-]*format"
        # Two builds in the same directory would disturb each other
        RESOURCE_LOCK act_build_directory
    )
endif()
