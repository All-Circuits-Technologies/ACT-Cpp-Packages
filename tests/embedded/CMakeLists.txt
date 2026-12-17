# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# =============================================================================
# Images for a Cortex-M4
# =============================================================================
# Each image links libraries as a firmware does, with the FreeRTOS kernel. It has no startup file
# and is never run: CTest only checks what the linker kept in it.
#
#   cmake --preset cortex-m4 && cmake --build --preset cortex-m4 && ctest --preset cortex-m4
# =============================================================================

# -----------------------------------------------------------------------------
# Helper: declare an image and the test that it holds no heap function.
#
#   act_add_embedded_image(<name> SOURCES <src>... LIBS <lib>...)
# -----------------------------------------------------------------------------
function(act_add_embedded_image image_name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})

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
