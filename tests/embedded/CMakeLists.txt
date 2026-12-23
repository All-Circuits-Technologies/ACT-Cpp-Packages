# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# =============================================================================
# Images for a Cortex-M4
# =============================================================================
# Each image links libraries as a firmware does, with the FreeRTOS kernel. It has no startup file
# and is never run: CTest only checks what the linker kept in it, and its size.
#
#   cmake --preset cortex-m4 && cmake --build --preset cortex-m4 && ctest --preset cortex-m4
# =============================================================================

# -----------------------------------------------------------------------------
# Helper: declare an image and the test that it holds no heap function.
#
#   act_add_embedded_image(<name> [WITH_PRINTF] SOURCES <src>... LIBS <lib>...)
#
# WITH_PRINTF is for an image that calls the printf of newlib-nano, which links malloc() and free()
# even where it does not call them. The test then only refuses operator new and delete: a direct call
# to malloc() would pass.
# -----------------------------------------------------------------------------
function(act_add_embedded_image image_name)
    cmake_parse_arguments(ARG "WITH_PRINTF" "" "SOURCES;LIBS" ${ARGN})

    add_executable(${image_name} ${ARG_SOURCES})
    target_link_libraries(${image_name} PRIVATE ${ARG_LIBS})
    target_link_options(${image_name}
        PRIVATE
        --specs=nosys.specs
        -nostartfiles
        # What the linker keeps starts from here
        -Wl,--entry=main
        -Wl,--gc-sections
    )

    add_test(NAME ${image_name}_has_no_heap
        COMMAND ${CMAKE_COMMAND}
            -D IMAGE=$<TARGET_FILE:${image_name}>
            -D NM=${CMAKE_NM}
            -D WITH_PRINTF=${ARG_WITH_PRINTF}
            -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/check_image.cmake
    )
endfunction()

# -----------------------------------------------------------------------------
# Images
# -----------------------------------------------------------------------------

act_add_embedded_image(ao_image
    SOURCES
    ao_image.cpp
    LIBS
    act_ao
    act_os
    freertos_kernel
)

act_add_embedded_image(embedded_base
    SOURCES
    embedded_base.cpp
    LIBS
    act_os
    freertos_kernel
)

act_add_embedded_image(stream_image
    SOURCES
    stream_image.cpp
    LIBS
    act_os
    act_stream
    freertos_kernel
)

act_add_embedded_image(timer_image
    SOURCES
    timer_image.cpp
    LIBS
    act_os
    act_timer
    freertos_kernel
)

# The same with the assertions of the C library kept, as a build without NDEBUG has them. Under
# FreeRTOS the checks of act_timer are configASSERT, which NDEBUG leaves, so this image is the one
# above as long as act_timer calls no assert(): it fails if one comes back, since assert() pulls the
# heap
get_target_property(act_timer_sources act_timer SOURCES)
list(TRANSFORM act_timer_sources PREPEND ${PROJECT_SOURCE_DIR}/lib/act_timer/)
add_library(act_timer_with_assert STATIC ${act_timer_sources})
target_include_directories(act_timer_with_assert PUBLIC ${PROJECT_SOURCE_DIR}/lib/act_timer/include)
target_link_libraries(act_timer_with_assert PUBLIC act_foundation act_os)
target_compile_options(act_timer_with_assert PRIVATE -UNDEBUG)

act_add_embedded_image(timer_image_with_assert
    SOURCES
    timer_image.cpp
    LIBS
    act_os
    act_timer_with_assert
    freertos_kernel
)
target_compile_options(timer_image_with_assert PRIVATE -UNDEBUG)

act_add_embedded_image(logger_image
    SOURCES
    logger_image.cpp
    LIBS
    act_logger
    act_os
    freertos_kernel
)

# What act_logger adds to a firmware that has the kernel and a mutex
find_program(ACT_SIZE arm-none-eabi-size REQUIRED)
add_test(NAME logger_image_is_small
    COMMAND ${CMAKE_COMMAND}
        -D IMAGE=$<TARGET_FILE:logger_image>
        -D BASE=$<TARGET_FILE:embedded_base>
        -D SIZE=${ACT_SIZE}
        -D LIMIT=8192
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_size.cmake
)

# The same loggers, for a component in C
act_add_embedded_image(logger_c_image WITH_PRINTF
    SOURCES
    logger_c_component.c
    logger_c_image.cpp
    LIBS
    act_logger
    act_os
    freertos_kernel
)

# The debug lines, below the ACT_LOG_MIN_LEVEL of the preset
foreach(image IN ITEMS logger_image logger_c_image)
    add_test(NAME ${image}_has_no_dropped_line
        COMMAND ${CMAKE_COMMAND}
            -D IMAGE=$<TARGET_FILE:${image}>
            -D OBJCOPY=${CMAKE_OBJCOPY}
            -D KEPT=KEPT
            -D DROPPED=DROPPED
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_dropped.cmake
    )
endforeach()
