# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# Fails if a text that should be dropped is in what is loaded on the target, and shows it.
#
#   cmake -D IMAGE=<elf> -D OBJCOPY=<objcopy of the toolchain> -D KEPT=<regex> -D DROPPED=<regex>
#       -P check_dropped.cmake

# Without the symbols and the debug information, which may hold the text
execute_process(
    COMMAND ${OBJCOPY} -O binary ${IMAGE} ${IMAGE}.bin
    COMMAND_ERROR_IS_FATAL ANY
)

# Without a text that is kept, an image would always pass
file(STRINGS ${IMAGE}.bin kept REGEX "${KEPT}")
if(NOT kept)
    message(FATAL_ERROR "${IMAGE}: no text '${KEPT}', the image cannot be checked")
endif()

file(STRINGS ${IMAGE}.bin dropped REGEX "${DROPPED}")
if(dropped)
    list(JOIN dropped "\n  " dropped)
    message(FATAL_ERROR "${IMAGE} holds texts that should be dropped:\n  ${dropped}")
endif()
