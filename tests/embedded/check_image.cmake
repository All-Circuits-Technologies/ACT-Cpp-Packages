# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Fails if an image holds a function of the heap, and names it.
#
#   cmake -D IMAGE=<elf> -D NM=<nm of the toolchain> -P check_image.cmake

execute_process(
    COMMAND ${NM} --demangle --defined-only ${IMAGE}
    OUTPUT_VARIABLE symbols
    COMMAND_ERROR_IS_FATAL ANY
)

# Without its symbols, an image would always pass
if(NOT symbols MATCHES " T main\n")
    message(FATAL_ERROR "${IMAGE}: no symbol 'main', the image cannot be checked")
endif()

# The whole line, so that neither the operator of a class nor a longer name is taken for the heap.
# Two matches cannot share a line feed, hence the doubled ones.
string(REPLACE "\n" "\n\n" symbols "\n${symbols}")
string(REGEX MATCHALL
    "\n[0-9a-f]+ [A-Za-z] (operator (new|delete)[^\n]*|_*(malloc|free)(_r)?)\n"
    heap_symbols
    "${symbols}"
)
if(heap_symbols)
    string(JOIN "" heap_symbols ${heap_symbols})
    message(FATAL_ERROR "${IMAGE} holds functions of the heap:${heap_symbols}")
endif()
