# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Fails if an image takes more flash than another one, beyond a limit in bytes.
#
#   cmake -D IMAGE=<elf> -D BASE=<elf> -D SIZE=<size of the toolchain> -D LIMIT=<bytes>
#       -P check_size.cmake

# The initial values of the data are in flash too
function(get_flash_size elf result)
    execute_process(
        COMMAND ${SIZE} --format=berkeley ${elf}
        OUTPUT_VARIABLE output
        COMMAND_ERROR_IS_FATAL ANY
    )
    if(NOT output MATCHES "\n *([0-9]+)[ \t]+([0-9]+)[ \t]")
        message(FATAL_ERROR "${elf}: cannot read its size in:\n${output}")
    endif()
    math(EXPR flash "${CMAKE_MATCH_1} + ${CMAKE_MATCH_2}")
    set(${result} ${flash} PARENT_SCOPE)
endfunction()

get_flash_size(${IMAGE} image_size)
get_flash_size(${BASE} base_size)
math(EXPR added "${image_size} - ${base_size}")

set(report "${IMAGE} takes ${added} bytes of flash more than ${BASE}, the limit is ${LIMIT}")
if(added GREATER_EQUAL LIMIT)
    message(FATAL_ERROR "${report}")
endif()
message(STATUS "${report}")
