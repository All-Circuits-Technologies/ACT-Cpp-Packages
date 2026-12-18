# SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com>
#
# SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

# The component that adds the libraries, as the README of act_os tells a project to
idf_component_register(REQUIRES esp_timer freertos)

set(ACT_OS_PORT act_os_espidf)
set(act_dir ${CMAKE_CURRENT_LIST_DIR}/../../../..)
foreach(library IN ITEMS act_foundation act_os act_ao act_stream act_timer)
    add_subdirectory(${act_dir}/lib/${library} ${CMAKE_CURRENT_BINARY_DIR}/${library})
endforeach()
target_link_libraries(${COMPONENT_LIB} INTERFACE act_os act_ao act_stream act_timer)
